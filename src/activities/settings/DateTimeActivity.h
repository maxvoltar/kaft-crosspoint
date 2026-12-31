#pragma once
#include <ctime>
#include <memory>

#include "ButtonChoiceActivity.h"
#include "activities/UiListActivity.h"

// Clock > Date and time: day, month, year, hour and minute set by hand, for
// devices without Wi-Fi at hand. Each row opens a radio list; a choice writes
// the RTC at once (seconds reset to 0).
class DateTimeActivity final : public UiListActivity {
 public:
  explicit DateTimeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  static constexpr int ITEM_COUNT = 5;

  // The local date as "20 December 2026" (needs >= 20 bytes). False if the
  // clock was never set or cannot be read.
  static bool formatDate(char* buf, size_t bufSize);
  // The same for a given date; month 1 to 12. False if there is no such month.
  static bool formatDate(char* buf, size_t bufSize, int day, int month, int year);

 private:
  int listCount() const override { return ITEM_COUNT; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  bool rowValueMedium(int) const override { return true; }

  // The local time the rows show and edit, read fresh from the clock each time.
  static void readClock(struct tm& local);
  // Writes `local` to the RTC as local time.
  static void writeClock(struct tm local);

  std::unique_ptr<ButtonChoiceActivity> choice_;

  // Row values (render task only); members so their pointers stay valid across the frame.
  char day_[3] = {0};
  char year_[5] = {0};
  char hour_[6] = {0};  // "23" or "11 PM"
  char minute_[3] = {0};
  freeink::ui::ListItem rowItems_[ITEM_COUNT]{};
};
