#pragma once

#include <Epub.h>

#include <memory>
#include <string>

#include "activities/UiListActivity.h"
#include "activities/reader/TocRowWindow.h"

// "Chapters" from Book details: the book's chapters, in the reader's chapter list rows (TocRowWindow).
// Tapping a chapter does nothing. Opening it loads the book, building its cache if it has none.
class BookChaptersActivity final : public UiListActivity {
 public:
  BookChaptersActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path);

  void onEnter() override;

 protected:
  int listCount() const override { return epub ? epub->getTocItemsCount() : 0; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  const char* headerTitle() const override;

 private:
  std::string path;
  std::unique_ptr<Epub> epub;  // null if the book could not be loaded
  TocRowWindow window;
};
