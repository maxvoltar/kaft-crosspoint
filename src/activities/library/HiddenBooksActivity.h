#pragma once

#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "components/OptionPopup.h"

// Settings > Library > Hidden books: tap reads a book, a long press can put it
// back in the Library (as the KOReader fork's Hidden books list).
class HiddenBooksActivity final : public UiListActivity {
 public:
  HiddenBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void render(RenderLock&&) override;

 private:
  int listCount() const override { return static_cast<int>(rowItems_.size()); }
  void buildScreen(UiScreen& screen) override;
  void drawChrome() override;
  const char* headerTitle() const override;
  UIIcon rowIcon(int) const override { return UIIcon::FileBook; }
  void activateIndex(int index) override;
  void onRowLongPress(int index) override;
  bool handleCustomInput() override;
  bool handleButtons() override;

  void rebuildRows();
  void showActions(int index);

  std::vector<std::string> paths_;   // newest hidden first
  std::vector<std::string> titles_;  // file name without folder or extension
  std::vector<freeink::ui::ListItem> rowItems_;
  OptionPopup popup_;
};
