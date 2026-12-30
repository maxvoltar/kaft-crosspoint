#include "ReaderToolbarUi.h"

#include <BoardConfig.h>
#include <GfxRenderer.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/kaftIcons.h"
#include "components/themes/kaft/KaftReaderMenu.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_DISMISS = 1;  // tap the page above the sheet
constexpr fui::ActionId ACTION_ITEM = 2;     // value = item index * 4 + part (see onAction)
constexpr fui::ActionId ACTION_KEY = 3;      // value = item index * 16 + key (grid order, see kaftReaderKeypad)

// Header band: status row (42 design px) then the title row (49).
constexpr int HEADER_H = 91;
constexpr int HEADER_ROW_H = 49;
constexpr int HEADER_BUTTON = 40;
constexpr int HEADER_ICON = 24;
constexpr int PAD = 16;
constexpr int GAP = 8;
constexpr int BUTTON_H = 40;     // Figma 244:15238
constexpr int SEGMENT_PAD = 16;  // segmented control block: 16 all round (Figma 261:55399); a divider below in a full-screen list
constexpr int SEGMENT_H = 40;
constexpr int SEGMENT_GAP = 2;
constexpr int CAPTION_GAP = 16;
constexpr int CAPTION_H = 20;
constexpr int TITLE_FONT = UI_12_FONT_ID;

int px(const GfxRenderer& r, const int design) { return kaftReaderPx(r, design); }

// The header band and its status strip, lowered with the status row by the board's bezel offset (X4 Pro) so
// the title row keeps its gap.
int headerH(const GfxRenderer& r) { return px(r, HEADER_H) + BoardConfig::ACTIVE.headerOffsetY; }
int statusStripH(const GfxRenderer& r) { return px(r, HEADER_H - HEADER_ROW_H) + BoardConfig::ACTIVE.headerOffsetY; }

::Rect asRect(const fui::Rect& r) { return ::Rect(r.x, r.y, r.width, r.height); }

fui::Rect box(const int x, const int y, const int w, const int h) {
  return fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w), static_cast<int16_t>(h)};
}

bool isRowKind(const ReaderToolbarUi::Kind kind) {
  return kind == ReaderToolbarUi::Kind::Row || kind == ReaderToolbarUi::Kind::Toggle ||
         kind == ReaderToolbarUi::Kind::Radio;
}
}  // namespace

ReaderToolbarUi::ReaderToolbarUi(GfxRenderer& renderer) : UiAppHost(renderer), gfx_(renderer) {}

void ReaderToolbarUi::begin() {
  resetUi();
  pendingId_ = 0;
  sheet_.clear();
  app.on(ACTION_DISMISS, &ReaderToolbarUi::onAction, this);
  app.on(ACTION_ITEM, &ReaderToolbarUi::onAction, this);
  app.on(ACTION_KEY, &ReaderToolbarUi::onAction, this);
  app.setScreen(&ReaderToolbarUi::screenFn, this);
}

void ReaderToolbarUi::render() { renderUi(); }

// Held frames are routed so a drag on a Slider track keeps reporting its position.
ReaderToolbarUi::Routed ReaderToolbarUi::route(const MappedInputManager& input) {
  pendingId_ = 0;
  pendingPermille_ = -1;
  const auto touch = routeTouch(input, false, true);
  Routed out;
  out.routed = touch.routed;
  out.id = pendingId_;
  out.permille = pendingPermille_;
  out.released = touch.snap.touchReleased;
  pendingId_ = 0;
  pendingPermille_ = -1;
  return out;
}

// The button cursor steps over text, the number entry (touch-only) and disabled rows.
bool ReaderToolbarUi::cursorSkips(const Item& item) {
  return item.kind == Kind::Caption || item.kind == Kind::NumberField || item.kind == Kind::Keypad ||
         (item.kind == Kind::Row && !item.enabled);
}

bool ReaderToolbarUi::moveCursor(const int direction) {
  if (sheet_.count <= 0) return false;
  // Header buttons sit outside the cursor's path: it starts on the first body item.
  if (sheet_.cursor < 0) {
    int first = 0;
    while (first < sheet_.count && (sheet_.items[first].kind == Kind::Header || cursorSkips(sheet_.items[first])))
      ++first;
    if (first >= sheet_.count) return false;
    int last = sheet_.count - 1;
    while (last > first && (sheet_.items[last].kind == Kind::Header || cursorSkips(sheet_.items[last]))) --last;
    sheet_.cursor = direction > 0 ? first : last;
    return true;
  }
  int next = sheet_.cursor + (direction > 0 ? 1 : -1);
  while (next >= 0 && next < sheet_.count && cursorSkips(sheet_.items[next])) next += direction > 0 ? 1 : -1;
  if (next < 0 || next >= sheet_.count) return false;
  sheet_.cursor = next;
  return true;
}

int ReaderToolbarUi::cursorId() const {
  if (sheet_.cursor < 0 || sheet_.cursor >= sheet_.count) return 0;
  const Item& item = sheet_.items[sheet_.cursor];
  return cursorSkips(item) ? 0 : item.id;
}

void ReaderToolbarUi::onAction(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<ReaderToolbarUi*>(user);
  if (event.action == ACTION_DISMISS) {
    self->pendingId_ = kDismiss;
  } else if (event.action == ACTION_KEY) {
    // Grid order: 1-9, delete (9), 0 (10), Confirm (11).
    const int index = event.value / 16;
    const int key = event.value % 16;
    if (index >= 0 && index < self->sheet_.count) {
      const Item& item = self->sheet_.items[index];
      self->pendingId_ = key == 9 ? item.id2 : key == 11 ? item.id3 : item.id + (key == 10 ? 0 : key + 1);
    }
  } else if (event.action == ACTION_ITEM) {
    // value = item index * 4 + part: 0 first target, 1 second (Pager next, Slider plus), 2 Slider track.
    const int index = event.value / 4;
    const int part = event.value % 4;
    if (index >= 0 && index < self->sheet_.count) {
      const Item& item = self->sheet_.items[index];
      if (part == 2) {
        self->pendingId_ = item.id3;
        self->pendingPermille_ = event.dragPermille;
      } else {
        self->pendingId_ = part == 1 ? item.id2 : item.id;
      }
    }
  }
  // A handled action repaints through the reader's own fast path.
  self->app.clearTapFlash();
}

void ReaderToolbarUi::screenFn(UiScreen& screen, void* user) {
  static_cast<ReaderToolbarUi*>(user)->buildSheet(screen);
}

bool ReaderToolbarUi::pagerInTitleRow(const GfxRenderer& r) { return r.getScreenWidth() > r.getScreenHeight(); }

int ReaderToolbarUi::pagerRowHeight(const GfxRenderer& r, const bool withPager) {
  return withPager && !pagerInTitleRow(r) ? kaftReaderRowHeight(r) : 0;
}

int ReaderToolbarUi::rowBudget(const GfxRenderer& r, const bool withPager, const bool overPage) {
  int t = 0, rt = 0, b = 0, l = 0;
  r.getOrientedViewableTRBL(&t, &rt, &b, &l);
  // Same chrome as buildSheet() for a sub-sheet.
  const int chrome = subSheetTop(r, overPage) + std::max(0, b) + pagerRowHeight(r, withPager);
  const bool landscape = r.getScreenWidth() > r.getScreenHeight();
  return r.getScreenHeight() * (landscape ? kMaxSheetPercentLandscape : kMaxSheetPercent) / 100 - chrome;
}

int ReaderToolbarUi::bandRowBudget(const GfxRenderer& r, const bool withPager) {
  int t = 0, rt = 0, b = 0, l = 0;
  r.getOrientedViewableTRBL(&t, &rt, &b, &l);
  const int belowBand =
      r.getScreenHeight() - headerH(r) - subSheetTop(r, false) - std::max(0, b) - pagerRowHeight(r, withPager);
  return std::min(belowBand, rowBudget(r, withPager, false));
}

int ReaderToolbarUi::subSheetTop(const GfxRenderer& r, const bool overPage) {
  return px(r, 8) + (overPage ? std::max(1, px(r, 1)) : 0) + kaftReaderSubHeaderHeight(r);
}

int ReaderToolbarUi::fullScreenRowBudget(const GfxRenderer& r, const int bottomReserve, const bool withPager) {
  return r.getScreenHeight() - bottomReserve - statusStripH(r) - kaftReaderSubHeaderHeight(r) -
         pagerRowHeight(r, withPager);
}

int ReaderToolbarUi::segmentBlockHeight(const GfxRenderer& r, const bool fullScreen) {
  const int padY = px(r, SEGMENT_PAD);
  return 2 * padY + px(r, SEGMENT_H) + (fullScreen ? std::max(1, px(r, 1)) : 0);
}

int ReaderToolbarUi::rowHeight(const GfxRenderer& r, const Item& it) {
  if (it.kind == Kind::Button) return px(r, GAP * 2) + px(r, BUTTON_H) + px(r, PAD);
  if (!it.detail || !*it.detail) return kaftReaderRowHeight(r);
  int t = 0, rt = 0, b = 0, l = 0;
  r.getOrientedViewableTRBL(&t, &rt, &b, &l);
  return kaftReaderDetailRowHeight(r, it.detail, r.getScreenWidth() - l - rt, it.child || it.kind == Kind::Radio);
}

// One pass sets every rect relative to the sheet top, the dock then fixes the
// sheet's place, and a second pass paints and registers the touch targets.
void ReaderToolbarUi::buildSheet(UiScreen& screen) {
  GfxRenderer& r = gfx_;
  const int W = r.getScreenWidth();
  int t = 0, rt = 0, b = 0, l = 0;
  r.getOrientedViewableTRBL(&t, &rt, &b, &l);
  const int pad = px(r, PAD);
  const int gap = px(r, GAP);
  const int contentLeft = l + pad;
  const int contentW = W - l - rt - 2 * pad;
  // Tiles: 3 across; the landscape main menu (Figma 488:34333) puts all six in one row.
  const bool landscapeTiles = !sheet_.sub && pagerInTitleRow(r);
  const int tilesPerRow = landscapeTiles ? 6 : 3;
  const int tileSide = (contentW - (tilesPerRow - 1) * gap) / tilesPerRow;
  const int rowW = W - l - rt;
  const int rowH = kaftReaderRowHeight(r);
  const bool sub = sheet_.sub;
  const bool full = sheet_.fullScreen;
  const bool overPage = sheet_.overPage && !full;
  const bool compactPager = sub && pagerInTitleRow(r);
  const int subH = sub ? kaftReaderSubHeaderHeight(r) : 0;
  const int line = std::max(1, px(r, 1));
  // Bezel clearance at the bottom: the sheet's paper runs to the glass edge, its
  // content stops this far above it.
  const int bottomInset = std::max(0, b);
  const int rule = std::max(1, px(r, 1));  // overPage: the sheet's top border

  // Pass 1: heights relative to the sheet top. `trailing` is the gap the last
  // item added below itself; `endPad` replaces it at the sheet's foot.
  int y = full ? statusStripH(r)
               : (sub ? subSheetTop(r, overPage) - subH : px(r, 16) + (overPage ? rule : 0));
  const int subY = y;
  y += subH;
  int trailing = 0;
  int endPad = pad;
  for (int i = 0; i < sheet_.count; ++i) {
    Item& it = sheet_.items[i];
    switch (it.kind) {
      case Kind::Header:
        break;  // placed in the header band below
      case Kind::Back:
        it.rect = box(0, 0, 0, 0);
        break;
      case Kind::Tile: {
        // Position within the run of consecutive tiles.
        int start = i;
        while (start > 0 && sheet_.items[start - 1].kind == Kind::Tile) --start;
        const int run = i - start;
        // A tile run in a sub-sheet is a block: 16 above and below, divider under.
        if (run == 0 && sub) y += pad;
        const int c = run % tilesPerRow;
        const int rowIdx = run / tilesPerRow;
        it.rect = box(contentLeft + c * (tileSide + gap), y + rowIdx * (tileSide + gap), tileSide, tileSide);
        // The run's last tile closes the group: advance once, after the last tile.
        const bool lastInRun = (i + 1 >= sheet_.count) || sheet_.items[i + 1].kind != Kind::Tile;
        if (lastInRun) {
          const int rows = run / tilesPerRow + 1;
          y += rows * tileSide + (rows - 1) * gap;
          if (sub && i + 1 < sheet_.count) {
            y += pad + line;  // 16 below the tiles, then the 1 px divider before what follows
            trailing = 0;
            endPad = 0;
          } else {
            trailing = gap * 2;
            y += trailing;
            endPad = pad;
          }
        }
        break;
      }
      case Kind::Row:
      case Kind::Toggle:
      case Kind::Radio: {
        const int h = rowHeight(r, it);
        it.rect = box(l, y, rowW, h);
        const bool more = (i + 1 < sheet_.count) && isRowKind(sheet_.items[i + 1].kind);
        // The last row has a divider only above something else: a full-width button, the pager or a segment block.
        const bool beforeButton = (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Button;
        const bool beforeSegment = (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Segment;
        const bool beforePager = !compactPager && (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Pager;
        it.divider = more || beforeButton || beforePager || beforeSegment;
        // Rows run flush to whatever follows and to the sheet foot (the last row
        // carries its own 16 px padding); only a full-width button gets 16 above it.
        const bool lastInRun = !more;
        y += h;
        if (lastInRun) {
          trailing = beforeButton ? gap * 2 : 0;
          y += trailing;
          endPad = 0;
        }
        break;
      }
      case Kind::Pager:
        if (compactPager) {
          // In the title row: adds no height and leaves the sheet's foot as the last item set it.
          const ::Rect at = kaftReaderCompactPagerRect(r, ::Rect(l, subY, rowW, subH), it.label.c_str());
          it.rect = box(at.x, at.y, at.width, at.height);
          break;
        }
        // Full-width row on the paper, under the last row's divider, flush to the sheet foot.
        it.rect = box(l, y, rowW, rowH);
        y += rowH;
        trailing = 0;
        endPad = 0;
        break;
      case Kind::Slider: {
        // The block carries its own padding and divider, so it runs flush to the sheet
        // foot; only a full-width button (Go to %'s Confirm) gets 16 above it.
        it.rect = box(l, y, rowW, kaftReaderSliderHeight(r));
        y += kaftReaderSliderHeight(r);
        const bool beforeButton = (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Button;
        // No divider under the last one, as with rows.
        it.divider = (i + 1 < sheet_.count) && !(compactPager && sheet_.items[i + 1].kind == Kind::Pager);
        trailing = beforeButton ? gap * 2 : 0;
        y += trailing;
        endPad = 0;
        break;
      }
      case Kind::Button:
        it.rect = box(contentLeft, y, contentW, px(r, BUTTON_H));
        y += px(r, BUTTON_H);
        trailing = gap * 2;
        y += trailing;
        endPad = pad;
        break;
      case Kind::Segment: {
        // Equal widths across the run, 2 px apart; the last takes the remainder.
        int start = i;
        while (start > 0 && sheet_.items[start - 1].kind == Kind::Segment) --start;
        int end = i;
        while (end + 1 < sheet_.count && sheet_.items[end + 1].kind == Kind::Segment) ++end;
        const int n = end - start + 1;
        const int segGap = px(r, SEGMENT_GAP);
        const int segPad = px(r, SEGMENT_PAD);
        const int areaX = l + segPad;
        const int areaW = rowW - 2 * segPad;
        const int segW = (areaW - (n - 1) * segGap) / n;
        const int idx = i - start;
        const int x = areaX + idx * (segW + segGap);
        const int w = i == end ? areaX + areaW - x : segW;
        it.rect = box(x, y + segPad, w, px(r, SEGMENT_H));
        if (i == end) {
          y += segPad + px(r, SEGMENT_H);
          trailing = 0;
          endPad = segPad;
          // In a list the block closes with its bottom padding and, unless it is last, a divider.
          if (full) {
            y += segPad + line;
            endPad = 0;
          }
        }
        break;
      }
      case Kind::NumberField:
        it.rect = box(l, y, rowW, kaftReaderNumberFieldHeight(r));
        y += kaftReaderNumberFieldHeight(r);
        trailing = 0;
        endPad = 0;
        break;
      case Kind::Keypad:
        // Runs flush to the sheet foot; its panel colour also fills the bezel clearance below.
        it.rect = box(l, y, rowW, kaftReaderKeypadHeight(r));
        y += kaftReaderKeypadHeight(r);
        trailing = 0;
        endPad = 0;
        break;
      case Kind::Caption:
        it.rect = box(l, y + px(r, CAPTION_GAP), rowW, px(r, CAPTION_H));
        y += px(r, CAPTION_GAP) + px(r, CAPTION_H);
        trailing = 0;
        endPad = px(r, SEGMENT_PAD);
        break;
    }
  }
  const int total = y - trailing + endPad + bottomInset;
  const ::Rect dock =
      full ? ::Rect(0, 0, W, std::max(0, r.getScreenHeight() - sheet_.bottomReserve)) : UITheme::getBottomDock(r, total);
  const int sheetTop = dock.y;
  if (full) {
    // Go to %: the keypad stands on the screen's foot, the field in the middle of what is left.
    int fieldBottom = dock.height;
    for (int i = sheet_.count - 1; i >= 0; --i) {
      Item& it = sheet_.items[i];
      if (it.kind == Kind::Keypad) {
        it.rect.y = static_cast<int16_t>(dock.height - bottomInset - it.rect.height);
        fieldBottom = it.rect.y;
      } else if (it.kind == Kind::NumberField) {
        const int top = subY + subH;
        it.rect.y = static_cast<int16_t>(top + (fieldBottom - top - it.rect.height) / 2);
      }
    }
  }

  // Header band.
  // At HEADER_STATUS_TOP below the bezel offset, where every other Kaft screen has it.
  const int bandY = BoardConfig::ACTIVE.headerOffsetY + BaseTheme::HEADER_STATUS_TOP;
  const int headerTop = statusStripH(r);  // title row starts under the status strip
  const int headerRowH = px(r, HEADER_ROW_H);
  const int button = px(r, HEADER_BUTTON);
  const int headerIcon = px(r, HEADER_ICON);

  if (!overPage && !full) {
    kaftReaderVeil(r, sheetTop);
    kaftReaderPaper(r, ::Rect(0, 0, W, headerH(r)));
    GUI.drawHeaderStatusRow(r, box(l, bandY, rowW, GUI.headerStatusRowStrip()));
  }

  // Title row: home (left), book title (centre), frontlight (right). Its 40 px
  // boxes sit where KaftHeader puts every other screen's title row: 8 above
  // the row's 1 px foot, so the gap under the status bar matches.
  const int titleY = headerTop + headerRowH - px(r, 1) - px(r, 8) - button;
  // A tall sheet in landscape (Scale L and up) would cut through the title: the row goes then.
  const bool titleHidden = sheetTop < titleY + (button + px(r, 16)) / 2;
  int headerHits = 0;
  for (int i = 0; i < sheet_.count; ++i) {
    Item& it = sheet_.items[i];
    if (it.kind != Kind::Header || overPage || full) continue;
    const bool leftSide = headerHits == 0;
    ++headerHits;
    if (titleHidden) {
      it.rect = {};
      continue;
    }
    const int x = leftSide ? l + px(r, GAP) : W - rt - px(r, GAP) - button;
    it.rect = box(x, titleY, button, button);
    if (it.icon) {
      drawIconArt(r, *it.icon, x + (button - headerIcon) / 2, titleY + (button - headerIcon) / 2, headerIcon, true);
    }
  }
  if (!overPage && !full && !titleHidden && !sheet_.headerTitle.empty()) {
    // Centred between the two buttons; a long title ends in "…" before them.
    const int inset = button + 2 * px(r, GAP);
    const int maxW = rowW - 2 * inset;
    const std::string shown = r.truncatedText(TITLE_FONT, sheet_.headerTitle.c_str(), maxW, EpdFontFamily::BOLD);
    const int textW = r.getTextWidth(TITLE_FONT, shown.c_str(), EpdFontFamily::BOLD);
    const int lh = r.getLineHeight(TITLE_FONT);
    if (maxW > 0 && textW <= maxW) {
      r.drawText(TITLE_FONT, l + (rowW - textW) / 2, titleY + (button - lh) / 2, shown.c_str(), true,
                 EpdFontFamily::BOLD);
    }
  }

  // Sheet.
  kaftReaderPaper(r, ::Rect(0, sheetTop, W, dock.height));
  if (full) GUI.drawHeaderStatusRow(r, box(l, bandY, rowW, GUI.headerStatusRowStrip()));
  // The panel stops above the page's status bar: nothing of the list reaches it.
  const auto savedClip = r.getClipRect();
  if (full) r.setClipRect(0, 0, W, dock.height);
  if (overPage) kaftReaderRule(r, ::Rect(0, sheetTop, W, rule));
  if (sub) {
    const ::Rect header(l, sheetTop + subY, rowW, subH);
    kaftReaderSubHeader(r, header, sheet_.title.c_str(), sheet_.titleValue.empty() ? nullptr : sheet_.titleValue.c_str());
    const ::Rect back = kaftReaderBackRect(r, header);
    // Back chevron target: the first Back item (there is one per sub-sheet).
    for (int i = 0; i < sheet_.count; ++i) {
      if (sheet_.items[i].kind == Kind::Back) {
        sheet_.items[i].rect = box(back.x, back.y, back.width, back.height);
        break;
      }
    }
  }

  for (int i = 0; i < sheet_.count; ++i) {
    Item& it = sheet_.items[i];
    if (it.kind == Kind::Header || it.kind == Kind::Back) continue;
    it.rect.y = static_cast<int16_t>(it.rect.y + sheetTop);
    const ::Rect rc = asRect(it.rect);
    switch (it.kind) {
      case Kind::Tile:
        kaftReaderTile(r, rc, it.icon, it.label.c_str(), it.sub.c_str());
        // A divider only separates the tiles from rows below them.
        if (sub && i + 1 < sheet_.count && sheet_.items[i + 1].kind != Kind::Tile) {
          kaftReaderRule(r, ::Rect(l, rc.y + rc.height + pad, rowW, line));
        }
        break;
      case Kind::Row:
      case Kind::Toggle: {
        const bool toggle = it.kind == Kind::Toggle;
        if (it.detail && *it.detail) {
          kaftReaderDetailRow(r, rc, it.label.c_str(), it.value.c_str(), it.detail, toggle, it.on, it.divider, it.child,
                              it.enabled);
          break;
        }
        kaftReaderRow(r, rc, it.label.c_str(), toggle ? nullptr : it.value.c_str(), it.divider, it.child);
        if (toggle) kaftReaderToggle(r, kaftReaderToggleRect(r, rc), it.on);
        break;
      }
      case Kind::Radio:
        kaftReaderRadioRow(r, rc, it.label.c_str(), it.value.c_str(), it.icon, it.on, it.divider, it.detail);
        break;
      case Kind::Pager:
        kaftReaderPager(r, rc, it.label.c_str(), it.enabled, it.enabled2, compactPager);
        break;
      case Kind::Slider:
        kaftReaderSlider(r, rc, it.label.c_str(), it.value.c_str(), it.level, it.divider);
        break;
      case Kind::Button:
        kaftReaderButton(r, rc, it.icon, it.label.c_str());
        break;
      case Kind::Segment: {
        const bool first = i == 0 || sheet_.items[i - 1].kind != Kind::Segment;
        const bool last = i + 1 >= sheet_.count || sheet_.items[i + 1].kind != Kind::Segment;
        kaftReaderSegment(r, rc, it.label.c_str(), it.on, first, last, it.icon);
        if (full && last && i + 1 < sheet_.count) {
          kaftReaderRule(r, ::Rect(l, rc.y + rc.height + px(r, SEGMENT_PAD), rowW, line));
        }
        break;
      }
      case Kind::NumberField:
        kaftReaderNumberField(r, rc, it.label.c_str(), it.on);
        break;
      case Kind::Keypad: {
        // The panel's colour runs on through the bezel clearance at the glass edge.
        const bool lastItem = i + 1 == sheet_.count;
        kaftReaderKeypad(r, lastItem ? ::Rect(rc.x, rc.y, rc.width, rc.height + bottomInset) : rc, it.on,
                         it.label.c_str(), it.pressed);
        break;
      }
      case Kind::Caption:
        kaftReaderCaption(r, rc, it.label.c_str());
        break;
      default:
        break;
    }
  }
  r.setClipRect(savedClip[0], savedClip[1], savedClip[2], savedClip[3]);
  // Back chevron is painted with the sub-header; Header items with the band.

  // Touch targets. The page above the sheet (below the header, if any) dismisses.
  const int dimTop = overPage ? 0 : headerH(r);
  if (!full && sheetTop > dimTop) {
    screen.frame().hit(box(0, dimTop, W, sheetTop - dimTop), ACTION_DISMISS, 0, fui::InputTouch);
  }
  for (int i = 0; i < sheet_.count; ++i) {
    const Item& it = sheet_.items[i];
    if (it.kind == Kind::Caption || (it.kind == Kind::Header && (overPage || titleHidden))) continue;
    if (it.kind == Kind::Row && !it.enabled) continue;
    // Off the panel, or crossing its foot over the live status bar: no touch target.
    if (full && it.kind != Kind::Back && it.rect.y + it.rect.height > dock.height) continue;
    if (it.kind == Kind::Pager) {
      const ::Rect prev = kaftReaderPagerPrevRect(r, asRect(it.rect), compactPager);
      const ::Rect next = kaftReaderPagerNextRect(r, asRect(it.rect), compactPager);
      screen.frame().hit(box(prev.x, prev.y, prev.width, prev.height), ACTION_ITEM, i * 4, fui::InputTouch);
      screen.frame().hit(box(next.x, next.y, next.width, next.height), ACTION_ITEM, i * 4 + 1, fui::InputTouch);
    } else if (it.kind == Kind::Slider) {
      ::Rect minus, track, plus;
      kaftReaderSliderRects(r, asRect(it.rect), minus, track, plus);
      screen.frame().hit(box(minus.x, minus.y, minus.width, minus.height), ACTION_ITEM, i * 4, fui::InputTouch);
      screen.frame().hit(box(plus.x, plus.y, plus.width, plus.height), ACTION_ITEM, i * 4 + 1, fui::InputTouch);
      screen.frame().hit(box(track.x, track.y, track.width, track.height), ACTION_ITEM, i * 4 + 2,
                         fui::InputTouch | fui::InputDrag);
    } else if (it.kind == Kind::NumberField) {
      // Only the clear button takes a tap; the field itself does nothing.
      if (it.on) {
        const ::Rect clear = kaftReaderNumberClearRect(r, asRect(it.rect));
        screen.frame().hit(box(clear.x, clear.y, clear.width, clear.height), ACTION_ITEM, i * 4, fui::InputTouch);
      }
    } else if (it.kind == Kind::Keypad) {
      for (int key = 0; key < 12; ++key) {
        if (key == 9 && !it.on) continue;
        const ::Rect kr = kaftReaderKeypadKeyRect(r, asRect(it.rect), key);
        screen.frame().hit(box(kr.x, kr.y, kr.width, kr.height), ACTION_KEY, i * 16 + key, fui::InputTouch);
      }
    } else {
      screen.frame().hit(it.rect, ACTION_ITEM, i * 4, fui::InputTouch);
    }
  }

  if (sheet_.cursor >= 0 && sheet_.cursor < sheet_.count) {
    const Item& it = sheet_.items[sheet_.cursor];
    kaftReaderFocus(r, asRect(it.rect));
  }
}
