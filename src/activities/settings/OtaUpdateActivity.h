#pragma once

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
#include "network/OtaUpdater.h"

class OtaUpdateActivity : public Activity {
  enum State {
    WIFI_SELECTION,
    CHECKING_FOR_UPDATE,
    WAITING_CONFIRMATION,
    UPDATE_IN_PROGRESS,
    NO_UPDATE,
    FAILED,
    FINISHED,
    SHUTTING_DOWN
  };

  State state = WIFI_SELECTION;
  uint32_t lastProgressMs = 0;
  OtaUpdater updater;
  // Optional detail line shown under the generic "Update failed" heading.
  // Points into the i18n string table (flash-resident, so no lifetime concern);
  // nullptr means no extra detail.
  const char* failedDetail = nullptr;
  // The new version's screen scrolls by whole rows (its two rows, then the heading and each line of What's new)
  // when they don't all fit. Written by render(), read by loop() under the render lock.
  int firstRow = 0;
  int shownRows = 0;
  int lastFirstRow = 0;

  void drawNewVersion();
  bool scrollNewVersion();
  void onWifiSelectionComplete(bool success);
  void runUpdateInstall();
  void showProgress();

 public:
  explicit OtaUpdateActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("OtaUpdate", renderer, mappedInput), updater() {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == CHECKING_FOR_UPDATE || state == UPDATE_IN_PROGRESS; }
  bool skipLoopDelay() override { return true; }  // Prevent power-saving mode
};
