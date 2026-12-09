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

// Header band: status row (42 design px) then the title row (49).
constexpr int HEADER_H = 91;
constexpr int HEADER_ROW_H = 49;
constexpr int HEADER_BUTTON = 40;
constexpr int HEADER_ICON = 24;
constexpr int PAD = 16;
constexpr int GAP = 8;
constexpr int BUTTON_H = 48;
constexpr int SEGMENT_PAD = 32;  // segmented control block: 32 around, 16 above the caption
constexpr int SEGMENT_H = 40;
constexpr int SEGMENT_GAP = 2;
constexpr int CAPTION_GAP = 16;
constexpr int CAPTION_H = 20;
constexpr int TITLE_FONT = UI_12_FONT_ID;

int px(const GfxRenderer& r, const int design) { return kaftReaderPx(r, design); }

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

bool ReaderToolbarUi::moveCursor(const int direction) {
  if (sheet_.count <= 0) return false;
  // Header buttons sit outside the cursor's path: it starts on the first body item.
  if (sheet_.cursor < 0) {
    int first = 0;
    while (first < sheet_.count && sheet_.items[first].kind == Kind::Header) ++first;
    if (first >= sheet_.count) return false;
    int last = sheet_.count - 1;
    while (last > first && (sheet_.items[last].kind == Kind::Header || sheet_.items[last].kind == Kind::Caption)) --last;
    sheet_.cursor = direction > 0 ? first : last;
    return true;
  }
  // A caption is text only: the cursor steps over it.
  int next = sheet_.cursor + (direction > 0 ? 1 : -1);
  while (next >= 0 && next < sheet_.count && sheet_.items[next].kind == Kind::Caption) next += direction > 0 ? 1 : -1;
  if (next < 0 || next >= sheet_.count) return false;
  sheet_.cursor = next;
  return true;
}

int ReaderToolbarUi::cursorId() const {
  if (sheet_.cursor < 0 || sheet_.cursor >= sheet_.count) return 0;
  return sheet_.items[sheet_.cursor].id;
}

void ReaderToolbarUi::onAction(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<ReaderToolbarUi*>(user);
  if (event.action == ACTION_DISMISS) {
    self->pendingId_ = kDismiss;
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
  const int tileSide = (contentW - 2 * gap) / 3;
  const int rowW = W - l - rt;
  const int rowH = kaftReaderRowHeight(r);
  const bool sub = sheet_.sub;
  const bool overPage = sheet_.overPage;
  const int subH = sub ? kaftReaderSubHeaderHeight(r) : 0;
  const int line = std::max(1, px(r, 1));
  // Bezel clearance at the bottom: the sheet's paper runs to the glass edge, its
  // content stops this far above it.
  const int bottomInset = std::max(0, b);
  const int rule = std::max(1, px(r, 1));  // overPage: the sheet's top border

  // Pass 1: heights relative to the sheet top. `trailing` is the gap the last
  // item added below itself; `endPad` replaces it at the sheet's foot.
  int y = px(r, sub ? 8 : 16) + (overPage ? rule : 0);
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
        const int c = run % 3;
        const int rowIdx = run / 3;
        it.rect = box(contentLeft + c * (tileSide + gap), y + rowIdx * (tileSide + gap), tileSide, tileSide);
        // The run's last tile closes the group: advance once, after the last tile.
        const bool lastInRun = (i + 1 >= sheet_.count) || sheet_.items[i + 1].kind != Kind::Tile;
        if (lastInRun) {
          const int rows = run / 3 + 1;
          y += rows * tileSide + (rows - 1) * gap;
          if (sub) {
            y += pad + line;  // 16 below the tiles, then the 1 px divider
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
        const bool detailed = it.kind != Kind::Radio && it.detail && *it.detail;
        const int h = detailed ? kaftReaderDetailRowHeight(r, it.detail, rowW, it.kind == Kind::Toggle) : rowH;
        it.rect = box(l, y, rowW, h);
        const bool more = (i + 1 < sheet_.count) && isRowKind(sheet_.items[i + 1].kind);
        // A run followed by a full-width button or the pager keeps its last divider.
        const bool beforeButton = (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Button;
        const bool beforePager = (i + 1 < sheet_.count) && sheet_.items[i + 1].kind == Kind::Pager;
        it.divider = more || beforeButton || beforePager;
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
        // Full-width row on the paper, under the last row's divider, flush to the sheet foot.
        it.rect = box(l, y, rowW, rowH);
        y += rowH;
        trailing = 0;
        endPad = 0;
        break;
      case Kind::Slider:
        it.rect = box(l, y, rowW, kaftReaderSliderHeight(r));
        it.divider = true;
        y += kaftReaderSliderHeight(r);
        trailing = gap * 2;
        y += trailing;
        endPad = pad;
        break;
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
        const int areaX = l + px(r, SEGMENT_PAD);
        const int areaW = rowW - 2 * px(r, SEGMENT_PAD);
        const int segW = (areaW - (n - 1) * segGap) / n;
        const int idx = i - start;
        const int x = areaX + idx * (segW + segGap);
        const int w = i == end ? areaX + areaW - x : segW;
        it.rect = box(x, y + px(r, SEGMENT_PAD), w, px(r, SEGMENT_H));
        if (i == end) {
          y += px(r, SEGMENT_PAD) + px(r, SEGMENT_H);
          trailing = 0;
          endPad = px(r, SEGMENT_PAD);
        }
        break;
      }
      case Kind::Caption:
        it.rect = box(l, y + px(r, CAPTION_GAP), rowW, px(r, CAPTION_H));
        y += px(r, CAPTION_GAP) + px(r, CAPTION_H);
        trailing = 0;
        endPad = px(r, SEGMENT_PAD);
        break;
    }
  }
  const int total = y - trailing + endPad + bottomInset;
  const ::Rect dock = UITheme::getBottomDock(r, total);
  const int sheetTop = dock.y;

  // Header band.
  const int bandY = BoardConfig::ACTIVE.headerOffsetY + (BaseTheme::HEADER_STATUS_TOP - UITheme::getInstance().getMetrics().topPadding);
  const int headerTop = px(r, HEADER_H - HEADER_ROW_H);  // title row starts under the status strip
  const int headerRowH = px(r, HEADER_ROW_H);
  const int button = px(r, HEADER_BUTTON);
  const int headerIcon = px(r, HEADER_ICON);

  if (!overPage) {
    kaftReaderVeil(r, sheetTop);
    kaftReaderPaper(r, ::Rect(0, 0, W, px(r, HEADER_H)));
    GUI.drawHeaderStatusRow(r, box(l, bandY, rowW, GUI.headerStatusRowStrip()));
  }

  // Title row: home (left), book title (centre), frontlight (right).
  const int titleY = headerTop + (headerRowH - button) / 2;
  int headerHits = 0;
  for (int i = 0; i < sheet_.count; ++i) {
    Item& it = sheet_.items[i];
    if (it.kind != Kind::Header || overPage) continue;
    const bool leftSide = headerHits == 0;
    ++headerHits;
    const int x = leftSide ? l + px(r, GAP) : W - rt - px(r, GAP) - button;
    it.rect = box(x, titleY, button, button);
    if (it.icon) {
      drawMaskArt(r, *it.icon, KAFT_ICON_SRC, x + (button - headerIcon) / 2, titleY + (button - headerIcon) / 2,
                  headerIcon, true);
    }
  }
  if (!overPage && !sheet_.headerTitle.empty()) {
    const int textW = r.getTextWidth(TITLE_FONT, sheet_.headerTitle.c_str(), EpdFontFamily::BOLD);
    const int lh = r.getLineHeight(TITLE_FONT);
    const int x = std::max(l + button + 2 * px(r, GAP), l + (rowW - textW) / 2);
    r.drawText(TITLE_FONT, x, headerTop + (headerRowH - lh) / 2, sheet_.headerTitle.c_str(), true,
               EpdFontFamily::BOLD);
  }

  // Sheet.
  kaftReaderPaper(r, ::Rect(0, sheetTop, W, dock.height));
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
        if (sub && (i + 1 >= sheet_.count || sheet_.items[i + 1].kind != Kind::Tile)) {
          kaftReaderRule(r, ::Rect(l, rc.y + rc.height + pad, rowW, line));
        }
        break;
      case Kind::Row:
      case Kind::Toggle: {
        const bool toggle = it.kind == Kind::Toggle;
        if (it.detail && *it.detail) {
          kaftReaderDetailRow(r, rc, it.label.c_str(), it.value.c_str(), it.detail, toggle, it.on, it.divider);
          break;
        }
        kaftReaderRow(r, rc, it.label.c_str(), toggle ? nullptr : it.value.c_str(), it.divider);
        if (toggle) kaftReaderToggle(r, kaftReaderToggleRect(r, rc), it.on);
        break;
      }
      case Kind::Radio:
        kaftReaderRadioRow(r, rc, it.label.c_str(), it.value.c_str(), it.icon, it.on, it.divider);
        break;
      case Kind::Pager:
        kaftReaderPager(r, rc, it.label.c_str(), it.enabled, it.enabled2);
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
        break;
      }
      case Kind::Caption:
        kaftReaderCaption(r, rc, it.label.c_str());
        break;
      default:
        break;
    }
  }
  // Back chevron is painted with the sub-header; Header items with the band.

  // Touch targets. The page above the sheet (below the header, if any) dismisses.
  const int dimTop = overPage ? 0 : px(r, HEADER_H);
  if (sheetTop > dimTop) {
    screen.frame().hit(box(0, dimTop, W, sheetTop - dimTop), ACTION_DISMISS, 0, fui::InputTouch);
  }
  for (int i = 0; i < sheet_.count; ++i) {
    const Item& it = sheet_.items[i];
    if (it.kind == Kind::Caption || (overPage && it.kind == Kind::Header)) continue;
    if (it.kind == Kind::Pager) {
      const ::Rect prev = kaftReaderPagerPrevRect(r, asRect(it.rect));
      const ::Rect next = kaftReaderPagerNextRect(r, asRect(it.rect));
      screen.frame().hit(box(prev.x, prev.y, prev.width, prev.height), ACTION_ITEM, i * 4, fui::InputTouch);
      screen.frame().hit(box(next.x, next.y, next.width, next.height), ACTION_ITEM, i * 4 + 1, fui::InputTouch);
    } else if (it.kind == Kind::Slider) {
      ::Rect minus, track, plus;
      kaftReaderSliderRects(r, asRect(it.rect), minus, track, plus);
      screen.frame().hit(box(minus.x, minus.y, minus.width, minus.height), ACTION_ITEM, i * 4, fui::InputTouch);
      screen.frame().hit(box(plus.x, plus.y, plus.width, plus.height), ACTION_ITEM, i * 4 + 1, fui::InputTouch);
      screen.frame().hit(box(track.x, track.y, track.width, track.height), ACTION_ITEM, i * 4 + 2,
                         fui::InputTouch | fui::InputDrag);
    } else {
      screen.frame().hit(it.rect, ACTION_ITEM, i * 4, fui::InputTouch);
    }
  }

  if (sheet_.cursor >= 0 && sheet_.cursor < sheet_.count) {
    const Item& it = sheet_.items[sheet_.cursor];
    kaftReaderFocus(r, asRect(it.rect));
  }
}
