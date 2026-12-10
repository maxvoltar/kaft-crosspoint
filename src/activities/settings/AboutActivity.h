#pragma once
#include <BoardConfig.h>

#include <string>

#include "activities/UiListActivity.h"
#include "components/RowPages.h"

// Read-only device information: detected hardware (device profile, display
// controller and panel, touch, frontlight, RTC, IMU), firmware version, MAC address, EEGO UID, and the SD card's
// size, used and free space. Rows are informational; activating one does nothing.
class AboutActivity final : public UiListActivity {
 public:
  explicit AboutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // The Picco adds a panel row and the EEGO A4 a UID row.
  static constexpr int ITEM_COUNT = 14 + FREEINK_DEVICE_PICCO + FREEINK_DEVICE_EEGO_A4;

  void onEnter() override;

 private:
  static constexpr freeink::ui::ActionId ACTION_PAGE = ACTION_USER;

  int listCount() const override { return pages_.count(ITEM_COUNT); }
  bool rowValueMedium(int) const override { return true; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override;

  RowPages pages_;
  std::string rowValues_[ITEM_COUNT];
  freeink::ui::ListItem rowItems_[ITEM_COUNT]{};
};
