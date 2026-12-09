#pragma once

#include <span>
#include <string>

#include "CrossPointSettings.h"
#include "HomeButtonSettings.h"
#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"

// The options of one button, opened from Button mapping: Shortcut and Home (tap, double tap, long
// press) or Volume (side button layout, orientation, long press). Rows are Kaft list rows with the
// current value; a row with choices opens the option sheet, an on/off row flips on tap.
class ButtonOptionsActivity final : public UiListActivity {
 public:
  enum class Kind : uint8_t { Shortcut, Home, Volume };
  ButtonOptionsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, Kind kind);

 private:
  static constexpr int MAX_ROWS = 3;

  struct RowDef {
    StrId title;
    StrId description;  // STR_NONE_OPT for none
    uint8_t CrossPointSettings::* field;
    std::span<const StrId> choices;       // labels shown in the option sheet; empty for an on/off row
    std::span<const StrId> valueLabels;   // shorter labels for the row value; empty = choices
  };

  const Kind kind;
  RowDef defs_[MAX_ROWS]{};
  int rowCount_ = 0;
  freeink::ui::ListItem rows_[MAX_ROWS]{};
  OptionPopup optionPopup;

  int listCount() const override { return rowCount_; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  bool handleCustomInput() override;
  void render(RenderLock&&) override;
  const char* valueText(const RowDef& def) const;
};
