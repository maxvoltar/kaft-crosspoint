#pragma once

#include <array>
#include <string>

#include "components/IconArt.h"
#include "components/MaskIcon.h"
#include "components/UiAppHost.h"

class GfxRenderer;
class MappedInputManager;

// Kaft reader menu sheet, painted over the page that is already on screen:
//
//  - a header band (status row, home button, book title, frontlight button);
//  - the page between header and sheet, dimmed by the 30% overlay;
//  - a bottom sheet: the main menu (2x3 tiles) or a sub-sheet (back header,
//    tile row, list rows, toggles, radio rows, pager, segmented control,
//    full-width button).
//
// A text settings sheet (Sheet::overPage) has no header band and no dim: the
// page stays fully visible above a sheet with a rule along its top.
//
// EpubReaderActivity owns the state: it fills the sheet model each render and
// interprets the action ids routed back. This class owns the layout, the touch
// targets FreeInkUI registers for it, and the button cursor.
class ReaderToolbarUi : public UiAppHost {
 public:
  // Id routed back when the page above the sheet is tapped.
  static constexpr int kDismiss = -1;

  enum class Kind : uint8_t {
    Header,  // header icon button (home, frontlight): fixed place in the band
    Back,    // sub-sheet back chevron
    Tile,    // 3-across square tile
    Row,     // label left, value right
    Toggle,  // row with a switch at the right
    Radio,   // picker row: radio icon, label, value; `icon` is a trailing mark
    Pager,   // "Page x of y": two chevron targets (id previous, id2 next)
    Slider,  // minus (id), plus (id2), drag track (id3); label = min text, value = max text, level = fill 0..1000
    Button,  // full-width plate button
    Segment, // one option of a segmented control (a run of Segments); `on` = selected; `icon` + empty label = icon only
    Caption, // centred secondary text under a segmented control
    NumberField,  // Go to %: digits in a boxed field; `label` = digits, `on` = show clear, id = clear target
    Keypad,  // Go to %: 3 x 4 numeric keys; id = id of "0" (digit d routes id + d), id2 = delete, id3 = confirm;
             // `on` = delete key shown, `label` = confirm text
  };

  struct Item {
    Kind kind = Kind::Row;
    int id = 0;             // routed id (Pager: previous; Slider: minus)
    int id2 = 0;            // Pager: next; Slider: plus
    int id3 = 0;            // Slider: track, reports a drag position
    int level = 0;          // Slider: fill in permille 0..1000
    bool on = false;        // Toggle state, Radio checked
    int pressed = -1;       // Keypad: key drawn pressed (grid order), -1 = none
    bool enabled = true;    // Pager: previous/next available (disabled ones draw gray); a Row with a detail:
                            // false = gray label, no input
    bool enabled2 = true;
    bool divider = false;  // Row/Toggle/Radio: rule below (not on the last row of a run)
    bool child = false;    // Row/Toggle: a property of the row above (arrow icon, label and description at x = 52)
    const IconArt* icon = nullptr;
    std::string label;
    std::string sub;       // Tile: second line
    std::string value;     // Row: right-hand value; Slider: max label
    const char* detail = nullptr;  // Row/Toggle: description under the label (taller row); static text
    freeink::ui::Rect rect{};  // logical px, set by render()
    freeink::ui::Rect rect2{}; // Pager: next chevron target
  };

  static constexpr int kMaxItems = 16;

  struct Sheet {
    std::string headerTitle;  // book title, centred in the header band
    bool sub = false;      // sub-sheet: back header with `title`
    bool overPage = false; // no header band or dim: the page stays visible above the sheet
    // Opaque panel instead of a sheet: status row, back header and rows from the top of the
    // screen down to `bottomReserve` px above the bottom edge, where the page's own status bar
    // stays visible as a live preview. No dismiss area, no dim, no header band (needs `sub`).
    bool fullScreen = false;
    int bottomReserve = 0;
    int backId = 0;        // routed when the back chevron is tapped
    std::string title;
    std::string titleValue;  // sub-sheet header, right-aligned (Go to %: "17%")
    std::array<Item, kMaxItems> items{};
    Item overflow{};       // scratch for add() past kMaxItems
    int count = 0;
    int cursor = -1;       // button cursor item index, -1 = none shown (kept across clear())
    void clear() {
      headerTitle.clear();
      sub = false;
      overPage = false;
      fullScreen = false;
      bottomReserve = 0;
      backId = 0;
      title.clear();
      titleValue.clear();
      for (int i = 0; i < count; ++i) {
        items[i].label.clear();
        items[i].sub.clear();
        items[i].value.clear();
      }
      count = 0;
    }
    // A full sheet drops the extra item: the returned scratch is never drawn.
    Item& add(Kind kind, int id) {
      Item& item = count < kMaxItems ? items[count++] : overflow;
      item = Item{};
      item.kind = kind;
      item.id = id;
      return item;
    }
  };

  struct Routed {
    int id = 0;            // 0 = nothing; kDismiss; or an Item id
    bool routed = false;   // a touch frame the chrome consumed
    int permille = -1;     // Slider track drag: 0..1000 across the track, -1 otherwise
    bool released = false; // the finger lifted on this frame (ends a drag or tap)
  };

  explicit ReaderToolbarUi(GfxRenderer& renderer);

  // Screen-entry reset + action wiring. Call once when the menu opens.
  void begin();
  // The model the next render() draws. Strings are copied into the items.
  Sheet& sheet() { return sheet_; }
  // Paint into the framebuffer (no refresh, no clear). Run from the render task.
  void render();
  // Route one loop-task input frame; returns the id it mapped to, if any.
  Routed route(const MappedInputManager& input);
  // Button cursor: moves to the next/previous focusable item. False at the ends.
  bool moveCursor(int direction);
  // Id of the focused item, 0 if none.
  int cursorId() const;

  // Paging for sub-sheets: a sheet is at most kMaxSheetPercent of the screen
  // height (kMaxSheetPercentLandscape when wider than tall). rowBudget() is the
  // height left for its rows (below the back header, above the bezel inset and,
  // with a pager, the pager row); rowHeight() is the height buildSheet() gives a row item.
  // When wider than tall the pager sits in the title row and takes no height.
  static bool pagerInTitleRow(const GfxRenderer& renderer);
  static constexpr int kMaxSheetPercent = 60;
  static constexpr int kMaxSheetPercentLandscape = 80;
  static int rowBudget(const GfxRenderer& renderer, bool withPager, bool overPage = true);
  // Row space of a sub-sheet under the header band (main menu style): the same cap,
  // and never more than the screen below the band.
  static int bandRowBudget(const GfxRenderer& renderer, bool withPager);
  // Top of a sub-sheet's first item: top padding (plus the top rule over the page) and the back header.
  static int subSheetTop(const GfxRenderer& renderer, bool overPage);
  static int rowHeight(const GfxRenderer& renderer, const Item& item);
  // Same for a Sheet::fullScreen panel: from below its back header to bottomReserve.
  static int fullScreenRowBudget(const GfxRenderer& renderer, int bottomReserve, bool withPager);
  // Height of a segmented-control block (with its divider in a full-screen panel).
  static int segmentBlockHeight(const GfxRenderer& renderer, bool fullScreen);

 private:
  static void screenFn(UiScreen& screen, void* user);
  static void onAction(const freeink::ui::ActionEvent& event, void* user);
  static bool cursorSkips(const Item& item);
  void buildSheet(UiScreen& screen);
  // Height a sheet's bottom pager row takes: 0 without one.
  static int pagerRowHeight(const GfxRenderer& renderer, bool withPager);

  GfxRenderer& gfx_;
  Sheet sheet_;
  int pendingId_ = 0;
  int pendingPermille_ = -1;
};
