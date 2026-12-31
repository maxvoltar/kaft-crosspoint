#include "ActivityManager.h"

#include <BlePageTurner.h>
#include <BoardConfig.h>
#include <FontCacheManager.h>
#include <FsHelpers.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <Memory.h>
#include <VectorFontSupport.h>

#include <algorithm>
#include <utility>

#include "Activity.h"
#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "SdCardFontSystem.h"
#include "boot_sleep/BootActivity.h"
#include "boot_sleep/SleepActivity.h"
#include "components/HeaderBackTapTarget.h"
#include "components/OptionPopup.h"
#include "components/StatusLine.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "home/CrashActivity.h"
#include "home/FileBrowserActivity.h"
#include "home/WelcomeActivity.h"
#include "library/LibraryListActivity.h"
#include "network/CrossPointWebServerActivity.h"
#include "network/UsbDriveActivity.h"
#include "plugins/PluginCatalogActivity.h"
#include "reader/ReaderActivity.h"
#include "reader/RemoteTurnGate.h"
#include "settings/OpdsServerListActivity.h"
#include "settings/SettingsListActivity.h"
#include "util/BmpViewerActivity.h"
#include "util/FrontlightPanelActivity.h"
#include "util/FullScreenMessageActivity.h"

static portMUX_TYPE activityManagerSpinlock = portMUX_INITIALIZER_UNLOCKED;

namespace {
constexpr char CONTROL_PANEL[] = "FrontlightPanel";
constexpr char WELCOME[] = "Welcome";
}

ActivityManager::ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : renderer(renderer), mappedInput(mappedInput), renderingMutex(xSemaphoreCreateMutex()) {
  assert(renderingMutex != nullptr && "Failed to create rendering mutex");
  stackActivities.reserve(10);
}

ActivityManager::~ActivityManager() { assert(false); /* should never be called */ }

void ActivityManager::begin() {
#if defined(configNUM_CORES) && configNUM_CORES > 1
  constexpr BaseType_t renderTaskCore = 1;
#else
  constexpr BaseType_t renderTaskCore = 0;
#endif
#if CROSSPOINT_VECTOR_FONTS
  // FreeType rasterization and bitmap UI fonts share this task. The bitmap
  // path peaks at 6.2KB (task high-water, S31). The vector-font chain — a
  // glyph fault during layout: expat + parser + layout frames plus the scan
  // converter's 4KB stack-resident FT_RENDER_POOL_SIZE band pool — measured
  // about 8KB on Xtensa boards and is unmeasured on RISC-V, where frames run
  // deeper. 16KB keeps headroom over both; measure the vector chain on this
  // architecture before trimming.
  constexpr uint32_t renderTaskStackBytes = 16384;
#else
  constexpr uint32_t renderTaskStackBytes = 8192;
#endif
  xTaskCreatePinnedToCore(&renderTaskTrampoline, "ActivityManagerRender",
                          renderTaskStackBytes,  // Stack size
                          this,                  // Parameters
                          1,                     // Priority
                          &renderTaskHandle,     // Task handle
                          renderTaskCore  // Keep long renders/cover decodes off CPU 0's idle watchdog when available
  );
  assert(renderTaskHandle != nullptr && "Failed to create render task");
}

void ActivityManager::renderTaskTrampoline(void* param) {
  auto* self = static_cast<ActivityManager*>(param);
  self->renderTaskLoop();
}

void ActivityManager::renderTaskLoop() {
  while (true) {
    const uint32_t wakes = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
#if CROSSPOINT_GRAY_UI
    // Read after the wake: a render that comes in between has its own wake.
    const bool settleOnly = settleRequested.exchange(false) && wakes == 1;
#else
    (void)wakes;
#endif
    // Acquire the lock before reading currentActivity to avoid a TOCTOU race
    // where the main task deletes the activity between the null-check and render().
    RenderLock lock;
    if (currentActivity) {
      HalPowerManager::Lock powerLock;  // Ensure we don't go into low-power mode while rendering
#if CROSSPOINT_GRAY_UI
      if (settleOnly) {
        // Checked again: a frame shown since the request starts the wait anew.
        if (renderer.softEdgesDue(millis())) renderer.settleSoftEdges();
        continue;
      }
#endif
      // Night mode is a global output polarity applied to every activity.
      // The sleep screen forces normal polarity itself (SleepActivity).
      display.setInverted(SETTINGS.screenInverted != 0);
#if CROSSPOINT_VECTOR_FONTS
      sdFontSystem.applyTextWeights();
#endif
      const uint32_t renderingVisit = screenVisit;
#if CROSSPOINT_GRAY_UI
      // Frames this render shows go out as 16-level images.
      const bool grayFrame = currentActivity->wantsGrayFrame() && renderer.beginGrayFrame();
#endif
      statusline::forgetClock();
      const bool sheetReplaced = OptionPopup::beginFrame();
      if (std::exchange(redrawUnderSheet, false) || sheetReplaced) drawUnderSheet(lock);
      NavTabBar::beginFrame();
      currentActivity->render(std::move(lock));
#if CROSSPOINT_GRAY_UI
      if (grayFrame) renderer.endGrayFrame();
#endif
      paintedVisit.store(renderingVisit, std::memory_order_release);
    }
    // Notify any task blocked in requestUpdateAndWait() that the render is done.
    TaskHandle_t waiter = nullptr;
    taskENTER_CRITICAL(&activityManagerSpinlock);
    waiter = waitingTaskHandle;
    waitingTaskHandle = nullptr;
    taskEXIT_CRITICAL(&activityManagerSpinlock);
    if (waiter) {
      xTaskNotify(waiter, 1, eIncrement);
    }
  }
}

// Draws the screen into the framebuffer without its sheet and without a refresh. Under the control
// panel that is the screen below it; else the current one, whose render then adds the sheet.
void ActivityManager::drawUnderSheet(RenderLock& lock) {
  const bool underPanel = currentActivity->name == CONTROL_PANEL;
  if (underPanel && stackActivities.empty()) return;
  Activity& screen = underPanel ? *stackActivities.back() : *currentActivity;
  OptionPopup::setHidden(true);
  renderer.holdDisplay(true);
  screen.render(std::move(lock));
  renderer.holdDisplay(false);
  OptionPopup::setHidden(false);
  if (underPanel) HeaderBackTapTarget::clear();  // the header below takes no taps
}

void ActivityManager::loop() {
#if CROSSPOINT_VECTOR_FONTS
  if (sdFontSystem.uiTtfFailed()) {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock()) {
      sdFontSystem.recoverUiFont(renderer);
      refreshSharedUiThemeTokens(makeUiTarget(renderer));
      requestUpdate();
    }
  }
#endif
  if (mappedInput.consumeSuppressedRelease()) return;

  if (currentActivity && currentActivity->requiresExclusiveStorageLoop()) {
    currentActivity->loop();
    // An exclusive-storage activity must restart rather than navigate away:
    // processing a pending action here could re-enable filesystem users while
    // the USB host still owns the raw SD card.
    if (requestedUpdate.exchange(false) && renderTaskHandle) {
      xTaskNotify(renderTaskHandle, 1, eIncrement);
    }
    return;
  }

#if CROSSPOINT_GRAY_UI_4TONE
  // Once scrolling has stopped, one clean frame clears what scroll steps shown
  // without a flash left behind. Not due while every step is a Direct frame.
  if (currentActivity && renderer.scrollSettleDue(millis())) {
    renderer.markSettleFrame();
    requestUpdate();
  }
#endif

  // Radio shutdown can defer a screen change after the outgoing activity has released its resources.
  if (currentActivity && pendingAction == PendingAction::None) {
    if (mappedInput.wasHomeGesture()) {
      if (currentActivity->handleHomeGesture()) {
        return;
      }
      if (!currentActivity->isHomeActivity()) {
        // Home closes Welcome for good, also from the control panel over it.
        const auto isWelcome = [](const auto& activity) { return activity->name == WELCOME; };
        if (isWelcome(currentActivity) || std::any_of(stackActivities.begin(), stackActivities.end(), isWelcome)) {
          WelcomeActivity::markSeen();
        }
        goHome();
        return;
      }
    }

    // Tap-first control-center entry: a tap on the status-bar band of the
    // top-level tab screens opens it, mirroring the top-edge swipe (which some
    // panels' etched glass makes unreliable). The reader keeps its clean page
    // (no status bar there to tap). Touch boards only, like the swipe itself.
    bool statusBarTap = false;
    if (mappedInput.hasTouch() && (currentActivity->name == "Home" ||
                                   (currentActivity->name == "Library" && GUI.hasLibraryHeader()) ||
                                   currentActivity->name == "FileBrowser" ||
                                   currentActivity->name == "Settings" || currentActivity->name == "SettingsList" ||
                                   currentActivity->name == "NetworkModeSelection")) {
      int tx = 0;
      int ty = 0;
      // The header back button shares this band; its taps stay Back.
      statusBarTap = mappedInput.wasScreenTapped(tx, ty) && ty < 44 && !HeaderBackTapTarget::contains(tx, ty);
    }
    if (mappedInput.hasTouch() && currentActivity->name != CONTROL_PANEL &&
        (statusBarTap || mappedInput.wasLightPanelGesture())) {
      if (statusBarTap) haptic_feedback::touchAction();  // the swipe-down gesture stays silent
      openControlPanel();
      return;
    }

    // The header back button is not an interactive UI element, so its tap vibrates here.
    if (mappedInput.hasTouch() && mappedInput.wasHeaderBackTap()) haptic_feedback::touchAction();

    // Bottom tab bar (touch themes): a tap on another tab replaces the whole
    // stack with that screen; a tap on the current tab does nothing. Only while
    // the last frame drew the bar: popups and menus draw none.
    const NavTabBar::Tab shownTab = NavTabBar::drawn();
    if (shownTab != NavTabBar::Tab::None) {
      int tx = 0;
      int ty = 0;
      if (mappedInput.wasScreenTapped(tx, ty)) {
        const NavTabBar::Tab tapped = NavTabBar::hit(renderer, tx, ty);
        if (tapped != NavTabBar::Tab::None) {
          if (tapped != shownTab) {
            haptic_feedback::touchAction();
            NavTabBar::open(tapped);
          }
          return;
        }
      }
    }

    // Note: do not hold a lock here, the loop() method must be responsible for acquire one if needed
    currentActivity->loop();
  }

  while (pendingAction != PendingAction::None) {
    // The page turner's radio gives its heap back before the next screen allocates. Its teardown
    // can span loop passes and runs outside the render lock.
    if (pendingAction != PendingAction::ReplaceForSleep &&
        !bleturner::beforeScreenChange(0, pendingActivity && pendingActivity->isReaderActivity())) {
      return;
    }
    if (pendingAction == PendingAction::Pop) {
      RenderLock lock;

      if (!currentActivity) {
        // Should never happen in practice
        LOG_ERR("ACT", "Pop set but currentActivity is null; ignoring pop request");
        pendingAction = PendingAction::None;
        continue;
      }

      mappedInput.discardBufferedTouch();
      ++screenVisit;
      ActivityResult pendingResult = std::move(currentActivity->result);

      // A missing book can pop the reader before it paints over the A4 splash.
      const bool panelClosed = currentActivity->name == CONTROL_PANEL;
      const bool cleanHome = BoardConfig::isEegoA4() && stackActivities.empty() && currentActivity->isReaderActivity();
      exitActivity(lock);
      pendingAction = PendingAction::None;

      if (stackActivities.empty()) {
        LOG_DBG("ACT", "No more activities on stack, going home");
        lock.unlock();  // goHome may acquire its own lock
        goHome(cleanHome);
        continue;  // Will launch goHome immediately

      } else {
        currentActivity = std::move(stackActivities.back());
        stackActivities.pop_back();
        LOG_DBG("ACT", "Popped from activity stack, new size = %zu", stackActivities.size());
        redrawUnderSheet = panelClosed && OptionPopup::anyOpen();
        // Handle result if necessary
        if (currentActivity->resultHandler) {
          LOG_DBG("ACT", "Handling result for popped activity");

          // Move it here to avoid the case where handler calling another startActivityForResult()
          auto handler = std::move(currentActivity->resultHandler);
          currentActivity->resultHandler = nullptr;
          lock.unlock();  // Handler may acquire its own lock
          handler(pendingResult);
        }
        if (lock.ownsLock()) lock.unlock();  // restoreOverlay() takes it

        // Request an update to ensure the popped activity gets re-rendered
        if (panelClosed) requestedUpdate = false;  // left by the panel: it would draw the screen twice
        if (pendingAction == PendingAction::None) {
          if (panelClosed && currentActivity->restoreOverlay()) {
            RenderLock flagLock;
            redrawUnderSheet = false;                                    // nothing renders now
            paintedVisit.store(screenVisit, std::memory_order_release);  // painted without the render task
          } else {
            requestUpdate();
          }
        }

        // Handler may request another pending action, we will handle it in the next loop iteration
        continue;
      }

    } else if (pendingActivity) {
      // Current activity has requested a new activity to be launched
      RenderLock lock;

      if (pendingAction == PendingAction::Replace || pendingAction == PendingAction::ReplaceForSleep) {
        redrawUnderSheet = false;
        // Destroy the current activity
        exitActivity(lock);
        // Clear the stack
        while (!stackActivities.empty()) {
          stackActivities.back()->onExit();
          stackActivities.pop_back();
        }
      } else if (pendingAction == PendingAction::Push) {
        if (pendingActivity->name == CONTROL_PANEL) {
          currentActivity->hideOverlay(lock);
          redrawUnderSheet = OptionPopup::anyOpen() || currentActivity->hasSelectionToolbar();
        }
        // Move current activity to stack
        stackActivities.push_back(std::move(currentActivity));
        // The parent's header back rect must not route taps on the pushed
        // screen (which may draw no header of its own).
        HeaderBackTapTarget::clear();
        LOG_DBG("ACT", "Pushed to activity stack, new size = %zu", stackActivities.size());
      }
      mappedInput.discardBufferedTouch();
      ++screenVisit;
      pendingAction = PendingAction::None;
      currentActivity = std::move(pendingActivity);

      lock.unlock();  // onEnter may acquire its own lock
      currentActivity->onEnter();

      // onEnter may request another pending action, we will handle it in the next loop iteration
      continue;
    }
  }

  if (requestedUpdate.exchange(false)) {
    // Using direct notification to signal the render task to update
    // Increment counter so multiple rapid calls won't be lost
    if (renderTaskHandle) {
      xTaskNotify(renderTaskHandle, 1, eIncrement);
    }
  }
#if CROSSPOINT_GRAY_UI
  // No tap to answer: draw the soft edges that quick frames left behind.
  else if (renderTaskHandle && !settleRequested && renderer.softEdgesDue(millis())) {
    settleRequested = true;
    xTaskNotify(renderTaskHandle, 1, eIncrement);
  }
#endif
}

void ActivityManager::exitActivity(const RenderLock& lock) {
  // Note: lock must be held by the caller
  if (currentActivity) {
    currentActivity->onExit();
    currentActivity.reset();
  }
  // The outgoing screen's header back button must not eat taps on the next
  // screen; the next header draw re-records it.
  HeaderBackTapTarget::clear();
}

void ActivityManager::replaceActivity(std::unique_ptr<Activity>&& newActivity) {
  mappedInput.resetHomeButtonInput();
  NavTabBar::beginFrame();  // the bar belongs to the screen being left
  // Note: no lock here, this is usually called by loop() and we may run into deadlock
  if (currentActivity) {
    // Defer launch if we're currently in an activity, to avoid deleting the current activity
    // leading to the "delete this" problem
    pendingActivity = std::move(newActivity);
    pendingAction = PendingAction::Replace;
  } else {
    // No current activity, safe to launch immediately
    mappedInput.discardBufferedTouch();
    currentActivity = std::move(newActivity);
    currentActivity->onEnter();
  }
}

void ActivityManager::goToFileTransfer() {
  replaceActivity(std::make_unique<CrossPointWebServerActivity>(renderer, mappedInput));
}

void ActivityManager::goToJoinNetwork() {
  // Post heap-defrag reboot: enter the web-server activity straight in Join
  // Network mode (skips mode selection, does not reboot again).
  replaceActivity(std::make_unique<CrossPointWebServerActivity>(renderer, mappedInput, /*startInJoinNetwork=*/true));
}

void ActivityManager::goToUsbDrive() {
#if FREEINK_CAP_USB_MSC
  auto activity = makeUniqueNoThrow<UsbDriveActivity>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("ACT", "OOM: USB Drive activity");
    return;
  }
  replaceActivity(std::move(activity));
#else
  LOG_ERR("ACT", "USB Drive requested in a build without USB Drive capability");
#endif
}

void ActivityManager::goToSettings(const SettingsSection openSection) {
  replaceActivity(std::make_unique<SettingsListActivity>(renderer, mappedInput, openSection));
}

void ActivityManager::goToClockSettings() {
  auto activity = makeUniqueNoThrow<SettingsListActivity>(renderer, mappedInput, SettingsSection::General,
                                                          /*openClock=*/true);
  if (!activity) {
    LOG_ERR("ACT", "OOM: settings activity");
    return;
  }
  replaceActivity(std::move(activity));
}

void ActivityManager::goToFileBrowser(std::string path) {
  replaceActivity(std::make_unique<FileBrowserActivity>(renderer, mappedInput, std::move(path)));
}

void ActivityManager::goToLibrary() {
  auto activity = makeUniqueNoThrow<LibraryListActivity>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("ACT", "OOM: library activity");
    return;
  }
  replaceActivity(std::move(activity));
}

void ActivityManager::goToBrowser() {
  // Always the list, also with one server: servers are added and edited there.
  auto activity = makeUniqueNoThrow<OpdsServerListActivity>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("ACT", "OOM: OPDS server list");
    return;
  }
  replaceActivity(std::move(activity));
}

void ActivityManager::goToPlugins() {
  replaceActivity(std::make_unique<PluginCatalogActivity>(renderer, mappedInput, /*rootMode=*/true));
}

void ActivityManager::goToReader(std::string path, const bool allowFastInitialRefresh) {
  if (path.empty()) {
    goToFileBrowser("/");
    return;
  }

  if (FsHelpers::hasImageExtension(path)) {
    auto activity = makeUniqueNoThrow<BmpViewerActivity>(renderer, mappedInput, std::move(path));
    if (!activity) {
      LOG_ERR("ACT", "OOM: bitmap viewer activity");
      return;
    }
    replaceActivity(std::move(activity));
    return;
  }

  auto activity = ReaderActivity::create(renderer, mappedInput, std::move(path), allowFastInitialRefresh);
  if (activity) {
    replaceActivity(std::move(activity));
  }
}

bool ActivityManager::goToSleep() {
  auto sleep = std::make_unique<SleepActivity>(renderer, mappedInput);
  auto* screen = sleep.get();
  replaceActivity(std::move(sleep));
  if (pendingAction == PendingAction::Replace) pendingAction = PendingAction::ReplaceForSleep;
  loop();  // Important: sleep screen must be rendered immediately, the caller will go to sleep right after this returns
  return currentActivity.get() == screen && !screen->drewGray16Image;
}

void ActivityManager::goToBoot() { replaceActivity(std::make_unique<BootActivity>(renderer, mappedInput)); }

void ActivityManager::goToFullScreenMessage(std::string message, EpdFontFamily::Style style, MessageIcon icon) {
  replaceActivity(std::make_unique<FullScreenMessageActivity>(renderer, mappedInput, std::move(message), style,
                                                              HalDisplay::FAST_REFRESH, icon));
}

void ActivityManager::goHome(bool cleanInitialRefresh) {
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // Leaving a book: its anti-aliased greys and the fast page turns before them
  // leave traces that a changed-pixels-only update keeps, so draw Home clean
  // (every pixel), as the vendor firmware does on a screen change from greys.
  // Screens opened from the book (menu, footnotes, dictionary, clip selection)
  // sit on the stack above the reader, so look through it. Matches the reader
  // activity names "EpubReader" and "XtcReader".
  // Kaft does not: its Library is a gray frame, which clears each changed pixel
  // itself, and after a black and white page the driver runs a clear cycle.
  if (BoardConfig::isMetalioEInk4Plus() && !UITheme::getInstance().isKaft()) {
    const auto isReader = [](const Activity* a) { return a && (a->name == "EpubReader" || a->name == "XtcReader"); };
    bool fromBook = isReader(currentActivity.get());
    for (const auto& a : stackActivities) fromBook = fromBook || isReader(a.get());
    if (fromBook) cleanInitialRefresh = true;
  }
#endif
  // EEGO A4: after a gray reader page, a fast refresh leaves the page ghosting
  // in Home's dithered areas.
  if (BoardConfig::isEegoA4() && isReaderActivity()) cleanInitialRefresh = true;
  // Once per reader, before the first Library.
  if (WelcomeActivity::due()) {
    if (auto welcome = makeUniqueNoThrow<WelcomeActivity>(renderer, mappedInput, cleanInitialRefresh)) {
      replaceActivity(std::move(welcome));
      return;
    }
    LOG_ERR("ACT", "OOM: welcome activity");
  }
  // The Library is the home screen.
  auto library = makeUniqueNoThrow<LibraryListActivity>(renderer, mappedInput);
  if (!library) {
    LOG_ERR("ACT", "OOM: library activity");
    return;
  }
  library->setCleanInitialRefresh(cleanInitialRefresh);
  replaceActivity(std::move(library));
}
void ActivityManager::goToCrashReport() { replaceActivity(std::make_unique<CrashActivity>(renderer, mappedInput)); }

void ActivityManager::pushActivity(std::unique_ptr<Activity>&& activity) {
  mappedInput.resetHomeButtonInput();
  NavTabBar::beginFrame();  // the bar belongs to the screen being left
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while pushActivity is not expected");
    pendingActivity.reset();
  }
  pendingActivity = std::move(activity);
  pendingAction = PendingAction::Push;
}

void ActivityManager::openControlPanel() {
  if (currentActivity && currentActivity->name == CONTROL_PANEL) return;
  pushActivity(std::make_unique<FrontlightPanelActivity>(renderer, mappedInput));
}

void ActivityManager::popActivity() {
  mappedInput.resetHomeButtonInput();
  NavTabBar::beginFrame();  // the bar belongs to the screen being left
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while popActivity is not expected");
    pendingActivity.reset();
  }
  pendingAction = PendingAction::Pop;
}

bool ActivityManager::preventAutoSleep() const { return currentActivity && currentActivity->preventAutoSleep(); }

bool ActivityManager::resetHomeBelow() {
  if (stackActivities.empty() || !stackActivities.back()->isHomeActivity()) return false;
  stackActivities.back()->handleHomeGesture();
  return true;
}

bool ActivityManager::requiresExclusiveStorageLoop() const {
  return currentActivity && currentActivity->requiresExclusiveStorageLoop();
}

bool ActivityManager::isReaderActivity() const {
  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity->isReaderActivity(); }) ||
         (currentActivity && currentActivity->isReaderActivity());
}

bool ActivityManager::isForegroundReader() const {
  return pendingAction == PendingAction::None && currentActivity && currentActivity->isReaderActivity();
}

bool ActivityManager::isRemoteReaderContext() const {
  return pendingAction == PendingAction::None && currentActivity && currentActivity->acceptsRemoteInput();
}

bool ActivityManager::remoteClick(const RemoteButton button) {
  if (!isRemoteReaderContext() || RenderLock::peek() || requestedUpdate.load()) return false;
  return mappedInput.injectRemoteClick(button);
}

bool ActivityManager::isForegroundHomeShown() const {
  return pendingAction == PendingAction::None && currentActivity && currentActivity->name == "Home" &&
         paintedVisit.load(std::memory_order_acquire) == screenVisit;
}

bool ActivityManager::remoteShortcut(const bool readerMenu) {
  if (!isForegroundReader()) return false;
  auto* reader = static_cast<ReaderActivity*>(currentActivity.get());
  if (!remoteTurnAccepted(reader->pageRendered.load(std::memory_order_acquire), RenderLock::peek(),
                          reader->inputOverPage())) {
    return false;
  }
  return reader->remoteShortcut(readerMenu);
}

bool ActivityManager::remoteTurn(const bool forward, const bool chapter) {
  if (!isRemoteReaderContext() || mappedInput.hasRemoteClick()) return false;
  auto* reader = isForegroundReader() ? static_cast<ReaderActivity*>(currentActivity.get()) : nullptr;
  if (!reader || reader->inputOverPage()) {
    return !chapter && remoteClick(forward ? RemoteButton::Next : RemoteButton::Previous);
  }
  if (!remoteTurnAccepted(reader->pageRendered.load(std::memory_order_acquire), RenderLock::peek(),
                          reader->inputOverPage())) {
    return false;
  }
  const bool turned = chapter ? reader->skipPages(forward ? 1 : -1) : reader->pageTurn(forward);
  if (turned) requestUpdate();
  return turned;
}

bool ActivityManager::handleForcedRefresh() { return currentActivity && currentActivity->handleForcedRefresh(); }

void ActivityManager::usbStateChanged() {
  if (currentActivity) currentActivity->onUsbStateChanged();
}

bool ActivityManager::skipLoopDelay() const { return currentActivity && currentActivity->skipLoopDelay(); }

ScreenshotInfo ActivityManager::getScreenshotInfo() const {
  if (currentActivity) {
    return currentActivity->getScreenshotInfo();
  }
  return {};
}

void ActivityManager::prepareForSleep() {
  RenderLock lock;
  for (const auto& activity : stackActivities) activity->prepareForSleep();
  if (currentActivity) currentActivity->prepareForSleep();
}

void ActivityManager::requestUpdate(bool immediate) {
  if (immediate) {
    if (renderTaskHandle) {
      xTaskNotify(renderTaskHandle, 1, eIncrement);
    }
  } else {
    // Deferring the update until current loop is finished
    // This is to avoid multiple updates being requested in the same loop
    requestedUpdate = true;
  }
}
void ActivityManager::requestUpdateAndWait() {
  if (!renderTaskHandle) {
    return;
  }

  // Atomic section to perform checks
  taskENTER_CRITICAL(&activityManagerSpinlock);
  auto currTaskHandler = xTaskGetCurrentTaskHandle();
  auto mutexHolder = xSemaphoreGetMutexHolder(renderingMutex);
  bool isRenderTask = (currTaskHandler == renderTaskHandle);
  bool alreadyWaiting = (waitingTaskHandle != nullptr);
  bool holdingRenderLock = (mutexHolder == currTaskHandler);
  if (!alreadyWaiting && !isRenderTask && !holdingRenderLock) {
    waitingTaskHandle = currTaskHandler;
  }
  taskEXIT_CRITICAL(&activityManagerSpinlock);

  // Render task cannot call requestUpdateAndWait() or it will cause a deadlock
  assert(!isRenderTask && "Render task cannot call requestUpdateAndWait()");

  // There should never be the case where 2 tasks are waiting for a render at the same time
  assert(!alreadyWaiting && "Already waiting for a render to complete");

  // Cannot call while holding RenderLock or it will cause a deadlock
  assert(!holdingRenderLock && "Cannot call requestUpdateAndWait() while holding RenderLock");

  xTaskNotify(renderTaskHandle, 1, eIncrement);
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}

// RenderLock

RenderLock::RenderLock(Mode mode) {
  isLocked = xSemaphoreTake(activityManager.renderingMutex, mode == Mode::Try ? 0 : portMAX_DELAY) == pdTRUE;
  assert((mode == Mode::Try || isLocked) && "Blocking render lock acquisition failed");
}

RenderLock::RenderLock(Activity&) : RenderLock(Mode::Blocking) {}

RenderLock::~RenderLock() {
  if (isLocked) {
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

void RenderLock::unlock() {
  if (isLocked) {
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

/**
 *
 * Checks if renderingMutex is busy.
 *
 * @return true if renderingMutex is busy, otherwise false.
 *
 */
bool RenderLock::peek() { return xQueuePeek(activityManager.renderingMutex, NULL, 0) != pdTRUE; };
