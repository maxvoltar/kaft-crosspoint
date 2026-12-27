#pragma once

#include <functional>
#include <vector>

#include "activities/UiListActivity.h"

/**
 * The configured OPDS servers, opened from Add books. A tap browses a server, a
 * hold edits or deletes it. The download folder and filename format sit below.
 */
class OpdsServerListActivity final : public UiListActivity {
 public:
  explicit OpdsServerListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;

 private:
  static constexpr freeink::ui::ActionId ACTION_ADD = ACTION_USER;
  int listCount() const override { return getItemCount(); }
  UIIcon rowIcon(int index) const override;
  static bool hasAddRow();
  int folderIndex() const;
  static void onAddEvent(const freeink::ui::ActionEvent& event, void* user);
  void editServer(int index);
  bool rowValueMedium(int) const override { return true; }
  // A full-screen radio list; `apply` runs when a choice is made, then it is saved.
  void openChoice(StrId title, std::vector<StrId> labels, int current, std::function<void(int)> apply);
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onRowLongPress(int index) override;
  bool handleButtons() override;
  void onBackButton() override;
  const char* headerTitle() const override;

  // Row structure (labels, actionValue; server subtitles), rebuilt only when
  // the server list itself reloads (rebuildRowItems(), called from onEnter()
  // and after returning from the server editor) — not on every repaint. The
  // folder/format rows' live subtitle is refreshed in place by buildScreen().
  std::vector<freeink::ui::ListItem> rowItems_;
  void rebuildRowItems();

  int getItemCount() const;
  void handleSelection(int selected);
};
