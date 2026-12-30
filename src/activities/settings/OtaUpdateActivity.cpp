#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <string>

#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/StatusMessage.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/OtaUpdater.h"

void OtaUpdateActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_ERR("OTA", "WiFi connection failed, exiting");
    finish();
    return;
  }

  LOG_DBG("OTA", "WiFi connected, checking for update");

  {
    RenderLock lock(*this);
    state = CHECKING_FOR_UPDATE;
  }
  requestUpdateAndWait();

  const auto res = updater.checkForUpdate();
  // NO_UPDATE here means the release carries no firmware asset for this board
  // (expected until per-board assets are published) — not a failure.
  if (res == OtaUpdater::NO_UPDATE) {
    LOG_DBG("OTA", "No firmware asset for this board in latest release");
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    return;
  }
  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update check failed: %d", res);
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    return;
  }

  if (!updater.isUpdateNewer()) {
    LOG_DBG("OTA", "No new update available");
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    return;
  }

  {
    RenderLock lock(*this);
    state = WAITING_CONFIRMATION;
  }
  requestUpdate();
}

void OtaUpdateActivity::onEnter() {
  Activity::onEnter();

  // Turn on WiFi immediately
  LOG_DBG("OTA", "Turning on WiFi...");
  WiFi.mode(WIFI_STA);

  // Launch WiFi selection subactivity
  LOG_DBG("OTA", "Launching WifiSelectionActivity...");
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OtaUpdateActivity::onExit() {
  Activity::onExit();

  // Success path reboots via the SHUTTING_DOWN state's plain ESP.restart()
  // (loop() above) so the new firmware boots normally. Back-out paths land
  // here with wifi still active; silent-restart to free the LWIP/mbedTLS
  // fragmentation, same as the other wifi activities.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void OtaUpdateActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_UPDATE));

  const Rect area = statusMessageArea(renderer, state == WAITING_CONFIRMATION);

  if (state == CHECKING_FOR_UPDATE) {
    drawStatusMessage(renderer, area, tr(STR_CHECKING_UPDATE), nullptr, 0, MessageIcon::KaftLogo);
  } else if (state == WAITING_CONFIRMATION) {
    drawStatusMessage(renderer, area, (std::string(tr(STR_NEW_VERSION)) + updater.getLatestVersion()).c_str(),
                      (std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION).c_str(), 0, MessageIcon::KaftLogo);
    GUI.drawWideButton(renderer, statusButtonRect(renderer), tr(STR_UPDATE), false);
  } else if (state == UPDATE_IN_PROGRESS) {
    const uint64_t done = updater.getProcessedSize();
    const uint64_t total = updater.getTotalSize();
    // Hundredths of a MB, not "%.2f": newlib keeps a float conversion's buffers, which fragment the heap.
    const auto hundredths = [](const uint64_t bytes) {
      return static_cast<unsigned>((bytes * 100 + 512 * 1024) / (1024 * 1024));
    };
    const unsigned doneMb = hundredths(done);
    const unsigned totalMb = hundredths(total);
    char size[40];
    snprintf(size, sizeof(size), "%u.%02u / %u.%02u MB", doneMb / 100, doneMb % 100, totalMb / 100, totalMb % 100);
    const int y = drawStatusMessage(renderer, area, tr(STR_UPDATING), size, statusProgressReserve(renderer),
                                    MessageIcon::Refresh);
    drawStatusProgress(renderer, area, y, total > 0 ? static_cast<int>(done * 100 / total) : 0);
  } else if (state == NO_UPDATE) {
    drawStatusMessage(renderer, area, tr(STR_NO_UPDATE), nullptr, 0, MessageIcon::Settings);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FAILED) {
    drawStatusMessage(renderer, area, tr(STR_UPDATE_FAILED), failedDetail, 0, MessageIcon::Settings);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FINISHED) {
    drawStatusMessage(renderer, area, tr(STR_UPDATE_COMPLETE), tr(STR_RESTARTING_HINT), 0, MessageIcon::KaftLogo);
  }

  renderer.displayBuffer();
}

// Called between two flash writes; returns when the frame is on the glass (UPDATE_PROGRESS_INTERVAL_MS).
void OtaUpdateActivity::showProgress() {
  if (millis() - lastProgressMs < UPDATE_PROGRESS_INTERVAL_MS) return;
  requestUpdateAndWait();
  lastProgressMs = millis();
}

void OtaUpdateActivity::runUpdateInstall() {
  LOG_DBG("OTA", "New update available, starting download...");
  {
    RenderLock lock(*this);
    state = UPDATE_IN_PROGRESS;
  }
  requestUpdateAndWait();
  lastProgressMs = millis();
  const auto res = updater.installUpdate([](void* ctx) { static_cast<OtaUpdateActivity*>(ctx)->showProgress(); }, this);

  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update failed: %d", res);
    {
      RenderLock lock(*this);
      failedDetail = res == OtaUpdater::WRONG_DEVICE_ERROR ? tr(STR_FIRMWARE_WRONG_DEVICE) : nullptr;
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = FINISHED;
  }
  requestUpdateAndWait();
  // Hold the completion screen briefly so the user sees it, then restart.
  delay(3000);
  {
    RenderLock lock(*this);
    state = SHUTTING_DOWN;
  }
}

void OtaUpdateActivity::loop() {
  if (state == WAITING_CONFIRMATION) {
    switch (statusConfirmInput(renderer, mappedInput)) {
      case StatusConfirm::Cancel:
        finish();
        break;
      case StatusConfirm::Confirm:
        runUpdateInstall();
        break;
      case StatusConfirm::None:
        break;
    }
    return;
  }

  if (state == FAILED) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    } else if (mappedInput.wasScreenTapped(x, y)) {
      haptic_feedback::touchAction();
      finish();
    }
    return;
  }

  if (state == NO_UPDATE) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    } else if (mappedInput.wasScreenTapped(x, y)) {
      haptic_feedback::touchAction();
      finish();
    }
    return;
  }

  if (state == SHUTTING_DOWN) {
    ESP.restart();
  }
}
