#pragma once

#include <functional>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"

// A full-screen list of radio rows for one setting: the current choice is checked, a tap applies
// the choice and returns. Rows that don't fit go to the next page with the bottom pager, spread
// evenly over the fewest pages (the Kaft paging rule).
class ButtonChoiceActivity final : public UiListActivity {
 public:
  ButtonChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, StrId title, std::vector<StrId> labels,
                       int current, std::function<void(int)> onSelect);
  // Runtime labels (font names, percentages).
  ButtonChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, StrId title,
                       std::vector<std::string> labels, int current, std::function<void(int)> onSelect);
  void onEnter() override;
  // Optional right-hand value per row (e.g. a time zone's UTC offset).
  void setValues(std::vector<std::string> rowValues) { values = std::move(rowValues); }
  // Optional trailing mark per row (e.g. the built-in font's Kaft mark).
  void setTrailingIcons(std::vector<UIIcon> rowIcons) { trailingIcons = std::move(rowIcons); }

 private:
  static constexpr freeink::ui::ActionId ACTION_PAGE = ACTION_USER;

  const StrId title;
  const std::vector<std::string> labels;
  std::vector<std::string> values;
  std::vector<UIIcon> trailingIcons;
  const int current;
  const std::function<void(int)> onSelect;
  std::vector<freeink::ui::ListItem> items_;
  int page_ = 0;
  int pages_ = 1;
  int perPage_ = 1;
  int pageRows_ = 0;
  bool startPageSet_ = false;
  bool cursorSet_ = false;

  int listCount() const override { return pageRows_; }
  UIIcon rowIcon(int index) const override;
  UIIcon rowTrailingIcon(int index) const override;
  bool rowValueMedium(int) const override { return true; }
  const char* headerTitle() const override { return I18N.get(title); }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onPageAction(const freeink::ui::ActionEvent& event);
  void changePage(int delta);
};
