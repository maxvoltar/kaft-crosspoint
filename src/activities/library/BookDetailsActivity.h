#pragma once

#include <atomic>
#include <string>
#include <vector>

#include "activities/UiListActivity.h"

// Kaft "Book details": one row per fact the book carries (title, author, status, rating, number of
// chapters, file name, language, series, ISBN, ASIN, and the start of its description, which a tap
// opens in full; rows with no value are left out). Chapters opens the list (BookChaptersActivity).
// The rating is always there: a tap on a star sets it.
// The title and the number in the series can be changed; the result is cancelled when neither was.
class BookDetailsActivity final : public UiListActivity {
 public:
  BookDetailsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path, std::string ownTitle,
                      std::string author);

  void onEnter() override;
  void onExit() override;

 protected:
  int listCount() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  const char* headerTitle() const override;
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
    enum class Action : uint8_t { None, EditTitle, Rate, Chapters, EditNumber };
    Action action = Action::None;  // what a tap does
  };

  void collect();
  void bindItems();
  void setRow(Row::Action action, std::string value);
  void editTitle();
  void editNumber();
  void setRating(uint8_t halves);
  void openChapters();

  std::string path;
  std::string ownTitle;  // the book's own
  std::string title;     // as shown: the typed one, if any
  std::string author;
  std::string series;
  std::atomic<uint8_t> rating{0};  // half stars; the render task reads it
  uint8_t openedRating = 0;        // as it was in onEnter()
  bool changed = false;
  std::vector<Row> rows;
  std::string description;  // plain text or HTML, as the book has it; its row is the last one
  bool descriptionHtml = false;
  std::vector<freeink::ui::ListItem> items;
};
