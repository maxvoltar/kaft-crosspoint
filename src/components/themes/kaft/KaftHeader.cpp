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
              const bool withDivider = true) {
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
              bottom - divider - D(r, 12) - D(r, belowDesign) - height, height};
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
  drawTitleRow(renderer, drawBand(*this, renderer, rect), title, subtitle, backButton, 0);
}

// The reader sub-header's value style (16 SemiBold, secondary gray), ending 16
// design px from the edge like the row values below it.
void KaftTheme::drawValueHeader(const GfxRenderer& r, Rect rect, const char* title, const char* value) const {
  const Band band = drawBand(*this, r, rect);
  const int w = r.getTextWidth(UI_HEADING_FONT_ID, value, BOLD);
  const int h = r.getLineHeight(UI_HEADING_FONT_ID);
  const int x = band.x1 - D(r, 8) - w;
  const int y = band.top + (band.height - h) / 2;
  r.drawText(UI_HEADING_FONT_ID, x, y, value, true, BOLD);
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

void KaftTheme::drawSegmentedHeader(const GfxRenderer& r, Rect rect, const SegmentedHeaderSpec& spec,
                                    SegmentedHeaderLayout& layout) const {
  layout = SegmentedHeaderLayout();
  const Band band = drawBand(*this, r, rect, FILTER_ROW + FILTER_GAP);

  // Actions, right-aligned: refresh, search, online; 40 px boxes with a 24 px icon.
  const int box = D(r, CONTENT);
  const int icon = D(r, 24);
  int x = band.x1;
  const auto action = [&](const MaskArt& art, Rect& hit) {
    x -= box;
    hit = Rect(x, band.top, box, band.height);
    drawMaskArt(r, art, KAFT_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon, true);
  };
  if (spec.online) action(icon_k_online, layout.online);
  if (spec.search) action(icon_k_search, layout.search);
  if (spec.refresh) action(icon_k_refresh, layout.refresh);
  // 8 px between a long title (search query) and the icons.
  drawTitleRow(r, band, spec.title, nullptr, spec.back, band.x1 - x + (x < band.x1 ? D(r, 8) : 0));

  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int x0 = rect.x + left + D(r, 16);
  const int width = rect.x + rect.width - right - D(r, 16) - x0;
  drawSegments(r, x0, band.top + band.height + D(r, FILTER_GAP), width, 32, spec, layout);
}

// Catalog screens: the Header title row with back, plus a 40 px search box at the right.
bool KaftTheme::drawSearchHeader(const GfxRenderer& r, Rect rect, const char* title, const bool search,
                                 Rect& searchHit) const {
  searchHit = Rect();
  const Band band = drawBand(*this, r, rect);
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

// Figma "Library" title row (Kaft home): the logo in a 40 px box at x=8 (not
// tappable), the name after it, and three 40 px action boxes at the right:
// frontlight, add, settings.
void KaftTheme::drawLibraryHeader(const GfxRenderer& r, Rect rect, const char* title, const bool divider,
                                  LibraryHeaderLayout& layout) const {
  layout = LibraryHeaderLayout();
  const Band band = drawBand(*this, r, rect, 0, divider);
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
  action(icon_k_settings, layout.settings);
  action(icon_k_add, layout.add);
  action(icon_k_frontlight, layout.frontlight);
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

void KaftTheme::drawBreadcrumbHeader(const GfxRenderer& r, Rect rect, const char* root, const char* path,
                                     BreadcrumbLayout& layout) const {
  layout.count = 0;
  Band band = drawBand(*this, r, rect);
  // Back first, then the path from x=52 like any titled header. A tap on the
  // box is routed as Back by HeaderBackTapTarget.
  band.x0 = drawBackBox(r, band, true);
  const int textY = band.textTop(r, TITLE_FONT);
  const int chevron = D(r, CHEVRON);
  const int step = D(r, SEGMENT_GAP) + chevron + D(r, CHEVRON_GAP);  // from a name's end to the next name

  // Measure the whole path: segment count and width.
  int count = 0;
  int fullWidth = r.getTextWidth(TITLE_FONT, root, BOLD);
  const char* p = path;
  const char* start;
  int len;
  while (nextSegment(p, start, len)) {
    ++count;
    fullWidth += step + r.getTextWidth(TITLE_FONT, Segment(start, len).text, BOLD);
  }
  const bool collapse = count >= 2 && (fullWidth > band.x1 - band.x0 || 1 + count > BREADCRUMB_MAX_PIECES);

  int x = band.x0;
  const auto piece = [&](const char* text, const int depth, const int maxW) {
    const int w = std::max(0, std::min(r.getTextWidth(TITLE_FONT, text, BOLD), maxW));
    drawFit(r, x, textY, text, maxW);
    if (layout.count < BREADCRUMB_MAX_PIECES) {
      // Taps get the gap on each side, so neighbours leave no dead space.
      const int pad = D(r, SEGMENT_GAP) / 2;
      layout.rect[layout.count] = Rect(x - pad, band.top, w + 2 * pad, band.height);
      layout.depth[layout.count++] = depth;
    }
    x += w;
  };
  const auto gap = [&] {
    x += D(r, SEGMENT_GAP);
    drawChevron(r, band, x);
    x += chevron + D(r, CHEVRON_GAP);
  };

  piece(root, 0, band.x1 - x);
  if (collapse) {
    gap();
    piece("\xe2\x80\xa6", count - 1, band.x1 - x);
  }
  p = path;
  for (int k = 1; nextSegment(p, start, len); ++k) {
    if (collapse && k < count) continue;
    gap();
    piece(Segment(start, len).text, k, band.x1 - x);
  }
}
