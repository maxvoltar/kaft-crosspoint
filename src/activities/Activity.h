#pragma once
#include <Logging.h>

#include <cassert>
#include <memory>
#include <string>
#include <utility>

#include "ActivityManager.h"  // for using the ActivityManager singleton
#include "ActivityResult.h"
#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "components/NavTabBar.h"
#include "RenderLock.h"
#include "util/ScreenshotInfo.h"

class Activity {
  friend class ActivityManager;

 protected:
  std::string name;
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;

  ActivityResultHandler resultHandler;
  ActivityResult result;

 public:
  explicit Activity(std::string name, GfxRenderer& renderer, MappedInputManager& mappedInput)
      : name(std::move(name)), renderer(renderer), mappedInput(mappedInput) {}
  virtual ~Activity() = default;
  virtual void onEnter();
  virtual void onExit();
  // Last chance to queue activity-owned state before sleep events are drained.
  virtual void prepareForSleep() {}
  virtual void loop() {}

  virtual void render(RenderLock&&) {}

  // If immediate is true, the update will be triggered immediately.
  // Otherwise, it will be deferred until the end of the current loop iteration.
  virtual void requestUpdate(bool immediate = false);

  // Request an immediate render and block until it completes.
  virtual void requestUpdateAndWait();

  virtual bool skipLoopDelay() { return false; }
  virtual bool preventAutoSleep() { return false; }
  // Exclusive storage activities suspend global controls and normal activity
  // transitions so no filesystem code races a raw SD-card owner.
  virtual bool requiresExclusiveStorageLoop() const { return false; }
  virtual bool isReaderActivity() const { return false; }
  virtual bool acceptsRemoteInput() const { return false; }
  // Returns true when the activity schedules its own forced refresh.
  virtual bool handleForcedRefresh() { return false; }
  // The cable went in or out, so the battery icon changes.
  virtual void onUsbStateChanged() { requestUpdate(); }
  virtual bool isHomeActivity() const { return false; }
  // The bottom tab this screen sits on (see NavTabBar); None draws no bar.
  virtual NavTabBar::Tab navTab() const { return NavTabBar::Tab::None; }
  // Bottom space the tab bar takes on this screen, 0 without one.
  int navTabHeight() const { return navTab() == NavTabBar::Tab::None ? 0 : NavTabBar::height(renderer); }
  // Every screen's displayBuffer() frames go out as a 16-level image on panels
  // that take one (see GfxRenderer::beginGrayFrame). Book pages and screens
  // that run their own grayscale passes over a full-screen image opt out.
  virtual bool wantsGrayFrame() const { return !isReaderActivity(); }
  virtual bool handleHomeGesture() { return false; }
  // The control panel is about to open over this screen: put the frame without this screen's own
  // menu or sheet back in the framebuffer, so the two never stack. Nothing is refreshed; the
  // panel's first frame shows it. A screen without one can use this as a notice. An OptionPopup needs no override,
  // ActivityManager hides it.
  virtual void hideOverlay(const RenderLock&) {}
  // The screen draws a toolbar over the page, which it leaves out while OptionPopup::isHidden().
  virtual bool hasSelectionToolbar() const { return false; }
  // The control panel closed: repaint the hidden menu. False asks for a normal render instead.
  virtual bool restoreOverlay() { return false; }
  virtual ScreenshotInfo getScreenshotInfo() const { return {}; }

  // Start a new activity without destroying the current one
  // Note: requestUpdate() will be invoked automatically once resultHandler finishes
  void startActivityForResult(std::unique_ptr<Activity>&& activity, ActivityResultHandler resultHandler);

  // Set the result to be passed back to the previous activity when this activity finishes
  void setResult(ActivityResult&& result);

  // Finish this activity and return to the previous one on the stack (if any)
  static void finish();

  // Convenience method to facilitate API transition to ActivityManager
  // TODO: remove this in near future
  static void onGoHome();
  static void onSelectBook(const std::string& path);
};
