#pragma once

#include <I18n.h>

#include <array>
#include <cstdint>
#include <string>

#include "CrossPointSettings.h"
#include "activities/UiListActivity.h"

// Kaft's Sleep screen settings on one page: what to show, with the options of the chosen one below it.
class SleepScreenActivity final : public UiListActivity {
 public:
  explicit SleepScreenActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  // Label of a SLEEP_SCREEN_MODE, also for the Display row.
  static StrId modeLabel(uint8_t mode);

  void onEnter() override;

 private:
  enum class Row : uint8_t { Mode, CoverSize, ClockCover, ClockStyle, Picture, PictureSize };
  struct Entry {
    Row row;
    uint8_t mode;
  };
  static constexpr int MAX_ROWS = 6;  // four modes and at most two options

  std::array<Entry, MAX_ROWS> entries_{};
  std::array<freeink::ui::ListItem, MAX_ROWS> items_{};
  int count_ = 0;
  std::string pictureName_;

  void rebuildRows();
  void openPicturePicker();
  // The settings byte a segmented row sets, and its choices.
  static bool segments(Row row, const StrId*& labels, int& count, uint8_t CrossPointSettings::*& field,
                       const uint8_t*& values);

  int listCount() const override { return count_; }
  UIIcon rowIcon(int index) const override;
  bool rowValueMedium(int) const override { return true; }
  void rowParts(int index, BaseTheme::ListRowSpec& spec) const override;
  void onRowPart(int value) override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override { return tr(STR_SLEEP_SCREEN); }
};
