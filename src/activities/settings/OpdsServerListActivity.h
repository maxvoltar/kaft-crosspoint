#pragma once

#include <functional>
#include <vector>

#include "activities/UiListActivity.h"
#include "components/RowPages.h"

/**
 * Activity showing the list of configured OPDS servers.
 * Allows adding new servers and editing/deleting existing ones.
 * When pickerMode is true, selecting a server navigates to the OPDS browser
 * instead of opening the editor (used from File Transfer).
 */
class OpdsServerListActivity final : public UiListActivity {
 public:
  explicit OpdsServerListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool pickerMode = false);

  void onEnter() override;

 private:
  static constexpr freeink::ui::ActionId ACTION_PAGE = ACTION_USER;

  int listCount() const override { return pages_.count(getItemCount()); }
  bool rowValueMedium(int) const override { return true; }
  // A full-screen radio list; `apply` runs when a choice is made, then it is saved.
  void openChoice(StrId title, std::vector<StrId> labels, int current, std::function<void(int)> apply);
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  // Picker mode backs out to the home menu rather than finishing.
  void onBackButton() override;
  const char* headerTitle() const override;

  bool pickerMode = false;
  RowPages pages_;

  // Row structure (labels, actionValue; server subtitles), rebuilt only when
  // the server list itself reloads (rebuildRowItems(), called from onEnter()
  // and after returning from the server editor) — not on every repaint. The
  // folder/format rows' live subtitle is refreshed in place by buildScreen().
  std::vector<freeink::ui::ListItem> rowItems_;
  void rebuildRowItems();

  int getItemCount() const;
  void handleSelection(int selected);
};
