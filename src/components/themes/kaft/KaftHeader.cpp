// Kaft screen header, from the Figma "Header" component: the status bar, then
// a 52 design px title row (16 left, 8 right, 12 below, 40 of content) and a
// 1 design px divider. Sizes are design px (designToLogical).
#include <BoardConfig.h>
#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "KaftTheme.h"
#include "UiFontIds.h"
#include "components/HeaderBackTapTarget.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/controlCenterIcons.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

namespace {
// Title and path: the largest bold UI face (the design's 22 px is not built in).
constexpr int TITLE_FONT = UI_12_FONT_ID;
constexpr int PILL_FONT = UI_10_FONT_ID;  // Medium 14 as bold, like the status bar
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int DIVIDER_LEVEL = KaftShade::DIVIDER;  // border/subtle
constexpr int VALUE_LEVEL = KaftShade::SECONDARY;  // text/secondary
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

constexpr int CONTENT = 40;  // design px
constexpr int CHEVRON = 18;
constexpr int SEGMENT_GAP = 8;  // name to the next chevron
constexpr int CHEVRON_GAP = 4;  // chevron to its name

struct Band {
  int x0, x1;     // text edges
  int top;        // top of the 40 px content
  int height;
  int textTop(const GfxRenderer& r, const int fontId) const {
    return top + D(r, 6) + (D(r, 28) - r.getLineHeight(fontId)) / 2;
  }
};

// Status row, divider and the geometry of the title row inside `rect`.
// `belowDesign` design px of extra content (the filter row) sit between the
// title row and the bottom padding. `withDivider` false leaves the line out (the
// Library home); the row keeps its place.
Band drawBand(const KaftTheme& theme, const GfxRenderer& r, const Rect& rect, const int belowDesign = 0,
              const bool withDivider = true, const int padDesign = 12) {
  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int shift = BaseTheme::HEADER_STATUS_TOP - UITheme::getInstance().getMetrics().topPadding;
  const int bandY = rect.y + BoardConfig::ACTIVE.headerOffsetY + shift;
  theme.drawHeaderStatusRow(
      r, freeink::ui::Rect{static_cast<int16_t>(rect.x + left), static_cast<int16_t>(bandY),
                           static_cast<int16_t>(rect.width - left - right), static_cast<int16_t>(rect.height)});

  const int bottom = rect.y + rect.height;
  const int divider = D(r, 1);
  if (withDivider) kaftGrayFill(r, rect.x, bottom - divider, rect.width, divider, DIVIDER_LEVEL);
  const int height = D(r, CONTENT);
  return Band{rect.x + left + D(r, 16), rect.x + rect.width - right - D(r, 8),
              bottom - divider - D(r, padDesign) - D(r, belowDesign) - height, height};
}

void drawFit(const GfxRenderer& r, const int x, const int y, const char* text, const int maxW) {
  if (maxW <= 0) return;
  if (r.getTextWidth(TITLE_FONT, text, BOLD) <= maxW) {
    r.drawText(TITLE_FONT, x, y, text, true, BOLD);
  } else {
    r.drawText(TITLE_FONT, x, y, r.truncatedText(TITLE_FONT, text, maxW, BOLD).c_str(), true, BOLD);
  }
}

// Path segments are not terminated, so measure and draw a bounded copy.
struct Segment {
  char text[160];
  Segment(const char* s, const int len) {
    const int n = std::min(len, static_cast<int>(sizeof(text)) - 1);
    memcpy(text, s, n);
    text[n] = '\0';
  }
};

// Next segment of "/a/b": advances `p` past it. false at the end.
bool nextSegment(const char*& p, const char*& start, int& len) {
  while (*p == '/') ++p;
  if (!*p) return false;
  start = p;
  while (*p && *p != '/') ++p;
  len = static_cast<int>(p - start);
  return true;
}

void drawChevron(const GfxRenderer& r, const Band& band, const int x) {
  const int size = D(r, CHEVRON);
  drawMaskIcon(r, icon_k_chevronRight.ink, KAFT_ICON_SRC, KAFT_ICON_SRC, true, x, band.top + (band.height - size) / 2,
               size, size, true, MASK_SECONDARY_LEVEL);
}
}  // namespace

namespace {
// Figma "Back Button": a 40 px box at x=8 with the 24 px chevron-left; the
// title text starts 4 px after the box. Returns where the text starts, and
// records the tap rect. Without touch there is no box and the text keeps band.x0.
int drawBackBox(const GfxRenderer& renderer, const Band& band, const bool backButton) {
  if (backButton && gpio.hasTouch()) {
    const int box = D(renderer, CONTENT);
    const int boxX = band.x0 - D(renderer, 16) + D(renderer, 8);
    const int icon = D(renderer, 24);
    drawMaskArt(renderer, icon_k_chevronLeft, KAFT_ICON_SRC, boxX + (box - icon) / 2,
                band.top + (band.height - icon) / 2, icon, true);
    HeaderBackTapTarget::set(boxX, band.top, box, box);
    return boxX + box + D(renderer, 4);
  }
  HeaderBackTapTarget::clear();
  return band.x0;
}

// Back arrow (touch boards), title and optional subtitle on the title row.
// `reserveRight` keeps room for the actions.
void drawTitleRow(const GfxRenderer& renderer, const Band& band, const char* title, const char* subtitle,
                  const bool backButton, const int reserveRight) {
  const int textX = drawBackBox(renderer, band, backButton);

  int textRight = band.x1 - reserveRight;
  if (subtitle && subtitle[0]) {
    const int w = renderer.getTextWidth(SMALL_FONT_ID, subtitle);
    renderer.drawText(SMALL_FONT_ID, band.x1 - w, band.top + (band.height - renderer.getLineHeight(SMALL_FONT_ID)) / 2,
                      subtitle);
    textRight -= w + D(renderer, 12);
  }
  drawFit(renderer, textX, band.textTop(renderer, TITLE_FONT), title, textRight - textX);
}
}  // namespace

void KaftTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                           const bool backButton) const {
  // Short bands (home) and untitled ones keep the shared layout.
  if (!title || rect.height < UITheme::getInstance().getMetrics().headerHeight) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  drawTitleRow(renderer, drawBand(*this, renderer, rect, 0, true, 8), title, subtitle, backButton, 0);
}

// The reader sub-header's value style (16 SemiBold, secondary gray), ending 16
// design px from the edge like the row values below it.
void KaftTheme::drawValueHeader(const GfxRenderer& r, Rect rect, const char* title, const char* value) const {
  const Band band = drawBand(*this, r, rect, 0, true, 8);
  // A long value (a network name) is cut so the title stays whole, but keeps at least a third of the row.
  const int titleX = gpio.hasTouch() ? band.x0 + D(r, 36) : band.x0;  // as drawBackBox
  const int row = band.x1 - D(r, 8) - titleX;
  const int room = std::max(row / 3, row - r.getTextWidth(TITLE_FONT, title, BOLD) - D(r, 8));
  const std::string shown = r.truncatedText(UI_HEADING_FONT_ID, value, room, BOLD);
  const int w = r.getTextWidth(UI_HEADING_FONT_ID, shown.c_str(), BOLD);
  const int h = r.getLineHeight(UI_HEADING_FONT_ID);
  const int x = band.x1 - D(r, 8) - w;
  const int y = band.top + (band.height - h) / 2;
  r.drawText(UI_HEADING_FONT_ID, x, y, shown.c_str(), true, BOLD);
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) r.tintGray(x, y, w, h, VALUE_LEVEL);
#endif
  drawTitleRow(r, band, title, nullptr, true, band.x1 - x + D(r, 8));
}

// Figma "Library" header: title row with action icons, then a segmented filter
// (40 + 8 + 36 design px) above the 12 px padding and the divider.
namespace {
constexpr int FILTER_ROW = 36;  // 32 control + 4 below
constexpr int FILTER_GAP = 8;   // title row to filter row

// One row of equal segments: corners 8, 2 design px apart, the selected one ink
// with a light label, a ring around the button cursor. `width` is physical px,
// `height` design px.
void drawSegments(const GfxRenderer& r, const int x0, const int y, const int width, const int height,
                  const BaseTheme::SegmentedHeaderSpec& spec, BaseTheme::SegmentedHeaderLayout& layout) {
  const int count = std::min(spec.count, BaseTheme::SEGMENTED_HEADER_MAX);
  if (count <= 0) return;
  const int gap = D(r, 2);
  const int h = D(r, height);
  const int ring = D(r, 3);
  layout.count = count;
  for (int i = 0; i < count; ++i) {
    const int sx = x0 + (width + gap) * i / count;
    const int ex = x0 + (width + gap) * (i + 1) / count - gap;
    const Rect rc(sx, y, ex - sx, h);
    layout.segment[i] = rc;
    const bool selected = i == spec.selected;
    kaftPlate(r, rc, D(r, 8), i == 0, i == count - 1, selected);
    const std::string text = r.truncatedText(PILL_FONT, spec.labels[i], rc.width - 2 * D(r, 8), BOLD);
    r.drawText(PILL_FONT, rc.x + (rc.width - r.getTextWidth(PILL_FONT, text.c_str(), BOLD)) / 2,
               rc.y + (rc.height - r.getLineHeight(PILL_FONT)) / 2, text.c_str(), !selected, BOLD);
    if (i == spec.focused) {
      r.drawRoundedRect(rc.x - ring, rc.y - ring, rc.width + 2 * ring, rc.height + 2 * ring, 2, D(r, 8) + ring, true);
    }
  }
}
}  // namespace

int KaftTheme::segmentedHeaderHeight(const GfxRenderer& renderer) const {
  return UITheme::getInstance().getMetrics().headerHeight + D(renderer, FILTER_ROW + FILTER_GAP);
}

// Book details (Figma 456:70050): a 40 px control 8 px under the title row, in a 48 px slot.
namespace {
constexpr int TALL_CONTROL = 40;
constexpr int TALL_GAP = 12;                         // title row to the control (Figma slot at y=52)
constexpr int TALL_BELOW = TALL_GAP + TALL_CONTROL;  // title row to the control's bottom edge
constexpr int TALL_EXTRA = 56;                       // Figma: 105 px header less the 49 px plain one
}  // namespace

int KaftTheme::tallSegmentedHeaderHeight(const GfxRenderer& renderer) const {
  return UITheme::getInstance().getMetrics().headerHeight + D(renderer, TALL_EXTRA);
}

void KaftTheme::drawSegmentedHeader(const GfxRenderer& r, Rect rect, const SegmentedHeaderSpec& spec,
                                    SegmentedHeaderLayout& layout) const {
  layout = SegmentedHeaderLayout();
  const Band band = drawBand(*this, r, rect, spec.tall ? TALL_BELOW : FILTER_ROW + FILTER_GAP, true, 12);

  // Actions, right-aligned: refresh, search, online; 40 px boxes with a 24 px icon.
  const int box = D(r, CONTENT);
  const int icon = D(r, 24);
  int x = band.x1;
  const auto action = [&](const MaskArt& art, Rect& hit) {
    x -= box;
    hit = Rect(x, band.top, box, band.height);
    drawMaskArt(r, art, KAFT_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon, true);
  };
  if (spec.online) action(icon_k_cloud, layout.online);
  if (spec.search) action(icon_k_search, layout.search);
  if (spec.refresh) action(icon_k_refresh, layout.refresh);
  // 8 px between a long title (search query) and the icons.
  drawTitleRow(r, band, spec.title, nullptr, spec.back, band.x1 - x + (x < band.x1 ? D(r, 8) : 0));

  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int x0 = rect.x + left + D(r, 16);
  const int width = rect.x + rect.width - right - D(r, 16) - x0;
  drawSegments(r, x0, band.top + band.height + D(r, spec.tall ? TALL_GAP : FILTER_GAP), width,
               spec.tall ? TALL_CONTROL : 32, spec, layout);
}

// Catalog screens: the Header title row with back, plus a 40 px search box at the right.
bool KaftTheme::drawSearchHeader(const GfxRenderer& r, Rect rect, const char* title, const bool search,
                                 Rect& searchHit) const {
  searchHit = Rect();
  const Band band = drawBand(*this, r, rect, 0, true, 8);
  int reserve = 0;
  if (search) {
    const int box = D(r, CONTENT);
    const int icon = D(r, 24);
    const int x = band.x1 - box;
    searchHit = Rect(x, band.top, box, band.height);
    drawMaskArt(r, icon_k_search, KAFT_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon,
                true);
    reserve = box + D(r, 8);  // 8 px between a long title and the icon
  }
  drawTitleRow(r, band, title ? title : "", nullptr, true, reserve);
  return true;
}

// OPDS servers: the Header title row with back, plus a 40 px box with the 24 px plus at the right.
bool KaftTheme::drawAddHeader(const GfxRenderer& r, Rect rect, const char* title, Rect& addHit) const {
  const Band band = drawBand(*this, r, rect, 0, true, 8);
  const int box = D(r, CONTENT);
  const int icon = D(r, 24);
  const int x = band.x1 - box;
  addHit = Rect(x, band.top, box, band.height);
  drawMaskArt(r, icon_cc_plus, CC_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon, true);
  drawTitleRow(r, band, title ? title : "", nullptr, true, box + D(r, 8));
  return true;
}

// Figma "Library" title row (Kaft home): the logo in a 40 px box at x=8 (not
// tappable), the name after it, and three 40 px action boxes at the right:
// frontlight, add, settings.
void KaftTheme::drawLibraryHeader(const GfxRenderer& r, Rect rect, const char* title, const bool divider,
                                  LibraryHeaderLayout& layout) const {
  layout = LibraryHeaderLayout();
  const Band band = drawBand(*this, r, rect, 0, divider, 8);
  const int box = D(r, CONTENT);
  const int icon = D(r, 24);
  const int logoX = band.x0 - D(r, 16) + D(r, 8);
  drawMaskArt(r, icon_k_logo, KAFT_ICON_SRC, logoX + (box - icon) / 2, band.top + (band.height - icon) / 2, icon,
              true);
  int x = band.x1;
  const auto action = [&](const MaskArt& art, Rect& hit) {
    x -= box;
    hit = Rect(x, band.top, box, band.height);
    drawMaskArt(r, art, KAFT_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon, true);
  };
  // Control panel on the far right, where the reader's header has it; then settings, a
  // divider (1 x 24 px with 8 px either side, Figma "Header" actions) and add books.
  action(icon_k_frontlight, layout.frontlight);
  action(icon_k_settings, layout.settings);
  // One panel px thicker than the other lines: this short one reads lighter.
  x -= D(r, 8) + D(r, 1);
  kaftGrayFill(r, x, band.top + (band.height - icon) / 2, D(r, 1), icon, DIVIDER_LEVEL, 1);
  x -= D(r, 8);
  action(icon_k_add, layout.add);
  // Title 4 px after the logo box (x=52), like the back-button title row.
  const int titleX = logoX + box + D(r, 4);
  drawFit(r, titleX, band.textTop(r, TITLE_FONT), title, x - D(r, 8) - titleX);
}

// Bottom band of the Library: 16 px padding around a 40 px control, which takes
// the tab bar's place. Only the segments are drawn; the title is not.
namespace {
constexpr int FOOTER_HEIGHT = 72;  // design px
constexpr int FOOTER_CONTROL = 40;
}  // namespace

int KaftTheme::segmentedFooterHeight(const GfxRenderer& renderer) const { return D(renderer, FOOTER_HEIGHT); }

void KaftTheme::drawSegmentedFooter(const GfxRenderer& r, Rect rect, const SegmentedHeaderSpec& spec,
                                    SegmentedHeaderLayout& layout) const {
  layout = SegmentedHeaderLayout();
  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int pad = D(r, 16);
  // The header's divider, mirrored: 1 design px along the top edge.
  if (spec.topDivider) kaftGrayFill(r, rect.x, rect.y, rect.width, D(r, 1), DIVIDER_LEVEL);
  drawSegments(r, rect.x + left + pad, rect.y + pad, rect.width - left - right - 2 * pad, FOOTER_CONTROL, spec, layout);
}

// Figma "Folder: empty" breadcrumb: a 57 design px bar (1 px top border, 16 px padding) of 15 px
// SemiBold names with an 18 px chevron between them, 8 px either side. Short paths show at
// their natural width. Otherwise the last name keeps its width, the others share what is left
// equally and are cut with an ellipsis, and a path of more than five pieces drops its middle
// folders behind a "more" icon.
constexpr int CRUMB_BAR = 57;
constexpr int CRUMB_PAD = 16;
constexpr int CRUMB_GAP = 8;
constexpr int CRUMB_SHOWN = 5;  // root, first folder, more, parent, current

int KaftTheme::breadcrumbBarHeight(const GfxRenderer& r) const { return D(r, CRUMB_BAR); }

void KaftTheme::drawBreadcrumbBar(const GfxRenderer& r, Rect rect, const char* root, const char* path,
                                  BreadcrumbLayout& layout) const {
  layout.count = 0;
  kaftGrayFill(r, rect.x, rect.y, rect.width, D(r, 1), DIVIDER_LEVEL);

  struct Piece {
    char text[160] = "";  // empty for the "more" icon
    int depth = 0;
    bool more = false;
  };
  const auto set = [](Piece& piece, const char* s, const int n, const int depth, const bool more) {
    const Segment seg(s, n);
    memcpy(piece.text, seg.text, sizeof(piece.text));
    piece.depth = depth;
    piece.more = more;
  };
  Piece pieces[BREADCRUMB_MAX_PIECES + 1];
  set(pieces[0], root, static_cast<int>(strlen(root)), 0, false);
  int count = 1;
  const char* p = path;
  const char* start;
  int len;
  int folders = 0;
  while (nextSegment(p, start, len)) ++folders;
  const bool collapse = 1 + folders > CRUMB_SHOWN;
  p = path;
  for (int k = 1; nextSegment(p, start, len); ++k) {
    if (collapse && k == 2) set(pieces[count++], "", 0, folders - 2, true);
    if (collapse && k >= 2 && k < folders - 1) continue;
    set(pieces[count++], start, len, k, false);
  }

  int left, top, right, bottom;
  r.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  const int x0 = rect.x + left + D(r, CRUMB_PAD);
  const int avail = rect.x + rect.width - right - D(r, CRUMB_PAD) - x0;
  const int chevron = D(r, CHEVRON);
  const int joint = D(r, CRUMB_GAP) + chevron + D(r, CRUMB_GAP);
  const int more = D(r, CHEVRON);

  int natural[BREADCRUMB_MAX_PIECES + 1];
  int total = joint * (count - 1);
  int flexCount = 0;
  int fixed = joint * (count - 1);
  for (int i = 0; i < count; ++i) {
    natural[i] = pieces[i].more ? more : r.getTextWidth(PILL_FONT, pieces[i].text, BOLD);
    total += natural[i];
    if (pieces[i].more || i == count - 1)
      fixed += natural[i];
    else
      ++flexCount;
  }
  const bool fits = total <= avail;
  const int share = flexCount > 0 ? std::max(0, (avail - fixed) / flexCount) : 0;

  const int lineH = r.getLineHeight(PILL_FONT);
  const int barBody = rect.height - D(r, 1);
  const int textY = rect.y + D(r, 1) + (barBody - lineH) / 2;
  const int iconY = rect.y + D(r, 1) + (barBody - chevron) / 2;
  const int pad = joint / 2;  // taps cover the label and half of each joint, so neighbours leave no dead space
  int x = x0;
  for (int i = 0; i < count; ++i) {
    const bool last = i == count - 1;
    int w = natural[i];
    if (!fits && !pieces[i].more && !last) w = share;
    if (last) w = std::min(w, x0 + avail - x);
    if (pieces[i].more) {
      drawMaskIcon(r, icon_k_more.ink, KAFT_ICON_SRC, KAFT_ICON_SRC, true, x, iconY, chevron, chevron, true,
                   MASK_SECONDARY_LEVEL);
    } else {
      const std::string shown = r.truncatedText(PILL_FONT, pieces[i].text, w, BOLD);
      r.drawText(PILL_FONT, x, textY, shown.c_str(), true, BOLD);
    }
    if (layout.count < BREADCRUMB_MAX_PIECES) {
      // The ends reach the bar's edges; the bar is 57 design px tall, above the 40 px minimum.
      const int hitLeft = i == 0 ? rect.x : x - pad;
      const int hitRight = last ? rect.x + rect.width : x + w + pad;
      layout.rect[layout.count] = Rect(hitLeft, rect.y, hitRight - hitLeft, rect.height);
      layout.depth[layout.count++] = pieces[i].depth;
    }
    x += w;
    if (!last) {
      x += D(r, CRUMB_GAP);
      drawMaskIcon(r, icon_k_chevronRight.ink, KAFT_ICON_SRC, KAFT_ICON_SRC, true, x, iconY, chevron, chevron, true,
                   MASK_SECONDARY_LEVEL);
      x += chevron + D(r, CRUMB_GAP);
    }
  }
}
