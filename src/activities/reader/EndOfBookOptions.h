#pragma once

#include <atomic>
#include <string>
#include <vector>

#include "BookRatingStore.h"
#include "components/UiAppHost.h"
#include "components/themes/BaseTheme.h"
#include "util/BookNames.h"

class GfxRenderer;
class MappedInputManager;

// Shared End-of-Book next-book menu for the EPUB and XTC readers. Collects up to
// MAX_SUGGESTIONS sibling books once per reader session, handles the menu input, and
// draws the end screen. With no suggestions the end screen keeps its historical
// plain-title look and behavior.
class EndOfBookOptions : private UiAppHost {
 public:
  enum class Action { None, Redraw, OpenBook, GoHome, LastPage };

  static constexpr size_t MAX_SUGGESTIONS = 3;

  explicit EndOfBookOptions(GfxRenderer& renderer);
  ~EndOfBookOptions();

  // Scans the book's folder for suggestions; no-op when already loaded. Call ONLY from
  // the reader's render() (the render task, serialized by RenderLock) — the loaded flag
  // is the release/acquire publication point that lets the main task read the finished
  // list safely.
  void loadOnce(const std::string& currentBookPath);

  // True when the suggestion menu is showing and should own the reader's input.
  bool menuActive() const;

  // Menu input handling, following the standard list idiom: a tap on a row opens it
  // (or Home), side Up/Down and front Left/Right move the selection (wrapping),
  // Confirm opens the selection, a tap on a star or Confirm on the stars rates the book, and a short Back press returns
  // to the last page of the book. Fills openPath when the result is OpenBook. Returns Action::None when nothing
  // relevant was pressed; callers continue their normal input path (keeping long-press Back to the file browser
  // working).
  Action handleMenuInput(const MappedInputManager& input, std::string* openPath);

  // Draws the full end screen (plain title, or the suggestion menu) onto a cleared buffer.
  void render(GfxRenderer& renderer, const MappedInputManager& input);

  // Kaft: the suggested books' missing cover thumbs, made after the screen shows. True while
  // one is still to make.
  bool coverWorkPending() const { return coverWork.load(std::memory_order_acquire); }
  // Makes the next missing thumb, one book per call. Main task, under the render lock. True
  // when the last one is done and the screen should redraw.
  bool makeNextCover();

 private:
  // The UiAppHost base hosts the suggestion list (themed rows, touch routing);
  // the title and button hints stay on the legacy UITheme calls.
  static void listScreen(UiScreen& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onStarEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiScreen& screen);
  // Kaft: the designed screen (see EndOfBookOptions.cpp).
  void renderKaft(GfxRenderer& r);

  GfxRenderer& renderer;
  std::string folder;
  // Written by the render task in loadOnce(), immutable afterwards; the main task only
  // reads it after isLoaded is observed true (acquire), so no further locking is needed.
  std::vector<std::string> names;
  std::vector<BookName> bookNames;  // Kaft: per suggestion its title and author
  // Main-task selection updates may overlap a repaint on the render task.
  std::atomic<int> selector{0};
  std::atomic<bool> isLoaded{false};

  // Row storage, built once in loadOnce() (same acquire/release publication
  // point as names — see isLoaded above) rather than per-render in
  // buildListScreen(): names.size() is capped at MAX_SUGGESTIONS and never
  // changes afterward, so a fixed-capacity array avoids any heap allocation
  // for the row list, both at load time and every subsequent repaint.
  static constexpr size_t MAX_ROWS = MAX_SUGGESTIONS + 1;  // + the trailing "Home" row
  std::string rowLabels[MAX_ROWS];
  freeink::ui::ListItem rowItems[MAX_ROWS]{};
  size_t rowCount = 0;
  // Kaft: tap rects of the covers (0..n-1) and the Home button (n); written by the render task.
  Rect kaftHits[MAX_ROWS];
  size_t kaftHitCount = 0;

  // Kaft: the rating under the message. For the buttons it is the entry after Home.
  std::string bookPath;            // set in loadOnce()
  std::atomic<uint8_t> rating{0};  // half stars
  uint8_t openedRating = 0;        // as it was in loadOnce()
  static constexpr size_t STARS = BookRatingStore::STARS;
  Rect starHits[STARS];
  bool starTapped = false;  // by onStarEvent during the current route() call
  void rate(uint8_t halves);
  void buildRowItems();

  // Kaft covers: per suggestion its thumb (the Library grid's size, so a book shown in the
  // grid already has it) and whether it is there. Written in loadOnce() (render task) and
  // by makeNextCover() under the render lock.
  std::string thumbs[MAX_SUGGESTIONS];
  BaseTheme::ListRowSpec::Cover coverStates[MAX_SUGGESTIONS]{};
  int thumbPixels = 0;
  std::atomic<bool> coverWork{false};
  void findCovers();

  // Row index dispatched by onRowEvent during the current route() call; -1 otherwise.
  int tappedRow = -1;

  std::string fullPath(size_t index) const;
};
