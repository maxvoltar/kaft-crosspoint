#pragma once

#include <Epub.h>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"
#include "activities/reader/TocRowWindow.h"

// Kaft "Book details": under a header that holds the Information / Chapters control, either one row
// per fact the book carries (title, author, status, rating, file name, language, series, ISBN, ASIN, and the
// start of its description, which a tap opens in full; rows with no value are left out) or the
// book's chapters, in the reader's chapter list rows (TocRowWindow). Tapping a chapter does nothing.
// The rating is always there: a tap on a star sets it.
// The title and the number in the series can be changed; the result is cancelled when neither was.
class BookDetailsActivity final : public UiListActivity {
 public:
  BookDetailsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path, std::string ownTitle,
                      std::string author);

  void onEnter() override;

 protected:
  int listCount() const override;
  freeink::ui::ListNav& activeNav() override { return chapters ? chaptersNav : nav; }
  bool handleCustomInput() override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
  void drawChrome() override;
  UIIcon rowIcon(int index) const override;
  bool rowValueMedium(int) const override { return true; }
  UIIcon rowTrailingIcon(int index) const override;
  uint8_t rowSubtitleLines() const override;
  void rowParts(int index, BaseTheme::ListRowSpec& spec) const override;
  void onRowPart(int star) override;
  void onBackButton() override;
  bool themedPartialRow() const override { return true; }

 private:
  struct Row {
    const char* label;
    std::string value;
    bool inSeries = false;  // the indented "Book in series" row
    std::string excerpt;    // two lines under the label
    enum class Edit : uint8_t { None, Title, Rating, Number };
    Edit edit = Edit::None;  // what a tap changes
  };

  void collect();
  void bindItems();
  void setRow(Row::Edit edit, std::string value);
  void editTitle();
  void editNumber();
  void setRating(uint8_t halves);
  void showChapters(bool show);

  std::string path;
  std::string ownTitle;  // the book's own
  std::string title;     // as shown: the typed one, if any
  std::string author;
  std::string series;
  std::atomic<uint8_t> rating{0};  // half stars; the render task reads it
  bool changed = false;
  std::vector<Row> rows;
  std::string description;  // plain text or HTML, as the book has it; its row is the last one
  bool descriptionHtml = false;
  std::vector<freeink::ui::ListItem> items;
  BaseTheme::SegmentedHeaderLayout headerHits;  // written by the render task
  bool chapters = false;                        // the Chapters tab is showing
  freeink::ui::ListNav chaptersNav;
  std::shared_ptr<Epub> epub;  // loaded from the book's cache the first time Chapters opens; null if it has none
  bool epubTried = false;
  TocRowWindow window;
};
