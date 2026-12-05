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
#include "components/HeaderBackTapTarget.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#include "components/icons/headerIcons.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

namespace {
// Title and path: the largest bold UI face (the design's 22 px is not built in).
constexpr int TITLE_FONT = UI_12_FONT_ID;
constexpr int PILL_FONT = UI_10_FONT_ID;  // Medium 14 as bold, like the status bar
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int DIVIDER_LEVEL = 3;  // #b8b6b2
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
// title row and the bottom padding.
Band drawBand(const KaftTheme& theme, const GfxRenderer& r, const Rect& rect, const int belowDesign = 0) {
  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int shift = BaseTheme::HEADER_STATUS_TOP - UITheme::getInstance().getMetrics().topPadding;
  const int bandY = rect.y + BoardConfig::ACTIVE.headerOffsetY + shift;
  theme.drawHeaderStatusRow(
      r, freeink::ui::Rect{static_cast<int16_t>(rect.x + left), static_cast<int16_t>(bandY),
                           static_cast<int16_t>(rect.width - left - right), static_cast<int16_t>(rect.height)});

  const int bottom = rect.y + rect.height;
  const int divider = D(r, 1);
  kaftGrayFill(r, rect.x, bottom - divider, rect.width, divider, DIVIDER_LEVEL);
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
// Back arrow (touch boards), title and optional subtitle on the title row.
// `reserveRight` keeps room for the actions.
void drawTitleRow(const GfxRenderer& renderer, const Band& band, const char* title, const char* subtitle,
                  const bool backButton, const int reserveRight) {
  int textX = band.x0;
  if (backButton && gpio.hasTouch()) {
    const int box = D(renderer, CONTENT);
    const int boxX = band.x0 - D(renderer, 16) + D(renderer, 4);
    const int icon = D(renderer, 24);
    freeink::ui::GfxRendererTarget target(renderer, true);
    target.bitmap(freeink::ui::Rect{static_cast<int16_t>(boxX + (box - icon) / 2),
                                    static_cast<int16_t>(band.top + (band.height - icon) / 2),
                                    static_cast<int16_t>(icon), static_cast<int16_t>(icon)},
                  freeink::ui::bitmapFromIcon(icon_header_back_32), freeink::ui::BitmapMode::Contain,
                  freeink::ui::Paint::solid(freeink::ui::Color::Black));
    HeaderBackTapTarget::set(boxX, band.top, box, box);
    textX = boxX + box;
  } else {
    HeaderBackTapTarget::clear();
  }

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

// Figma "Library" header: title row with action icons, then a segmented filter
// (40 + 8 + 36 design px) above the 12 px padding and the divider.
namespace {
constexpr int FILTER_ROW = 36;  // 32 control + 4 below
constexpr int FILTER_GAP = 8;   // title row to filter row
}  // namespace

int KaftTheme::segmentedHeaderHeight(const GfxRenderer& renderer) const {
  return UITheme::getInstance().getMetrics().headerHeight + D(renderer, FILTER_ROW + FILTER_GAP);
}

void KaftTheme::drawSegmentedHeader(const GfxRenderer& r, Rect rect, const SegmentedHeaderSpec& spec,
                                    SegmentedHeaderLayout& layout) const {
  layout = SegmentedHeaderLayout();
  const Band band = drawBand(*this, r, rect, FILTER_ROW + FILTER_GAP);

  // Actions, right-aligned: refresh then search, 40 px boxes with a 24 px icon.
  const int box = D(r, CONTENT);
  const int icon = D(r, 24);
  int x = band.x1;
  const auto action = [&](const MaskArt& art, Rect& hit) {
    x -= box;
    hit = Rect(x, band.top, box, band.height);
    drawMaskArt(r, art, KAFT_ICON_SRC, x + (box - icon) / 2, band.top + (band.height - icon) / 2, icon, true);
  };
  if (spec.search) action(icon_k_search, layout.search);
  if (spec.refresh) action(icon_k_refresh, layout.refresh);
  // 8 px between a long title (search query) and the icons.
  drawTitleRow(r, band, spec.title, nullptr, spec.back, band.x1 - x + (x < band.x1 ? D(r, 8) : 0));

  // Segmented control: group corners 8, equal slots 2 apart, selected = ink.
  const int count = std::min(spec.count, SEGMENTED_HEADER_MAX);
  if (count <= 0) return;
  int t, right, b, left;
  r.getOrientedViewableTRBL(&t, &right, &b, &left);
  const int gap = D(r, 2);
  const int x0 = rect.x + left + D(r, 16);
  const int width = rect.x + rect.width - right - D(r, 16) - x0;
  const int y = band.top + band.height + D(r, FILTER_GAP);
  const int h = D(r, 32);
  const int ring = D(r, 3);
  layout.count = count;
  for (int i = 0; i < count; ++i) {
    const int sx = x0 + (width + gap) * i / count;
    const int ex = x0 + (width + gap) * (i + 1) / count - gap;
    const Rect rc(sx, y, ex - sx, h);
    layout.segment[i] = rc;
    const bool selected = i == spec.selected;
    kaftPlate(r, rc, D(r, 8), i == 0, i == count - 1, selected);
    // The selected segment shows the sort direction: a 6x4 triangle after the label.
    const bool arrow = selected && spec.sortArrow != 0;
    const int arrowW = arrow ? D(r, 6) : 0;
    const int arrowGap = arrow ? D(r, 4) : 0;
    const std::string text =
        r.truncatedText(PILL_FONT, spec.labels[i], rc.width - 2 * D(r, 8) - arrowW - arrowGap, BOLD);
    const int textW = r.getTextWidth(PILL_FONT, text.c_str(), BOLD);
    const int tx = rc.x + (rc.width - textW - arrowGap - arrowW) / 2;
    r.drawText(PILL_FONT, tx, rc.y + (rc.height - r.getLineHeight(PILL_FONT)) / 2, text.c_str(), !selected, BOLD);
    if (arrow) {
      const int ax = tx + textW + arrowGap;
      const int ah = D(r, 4);
      const int ay = rc.y + (rc.height - ah) / 2;
      const int up = spec.sortArrow > 0;
      const int xs[3] = {ax, ax + arrowW, ax + arrowW / 2};
      const int ys[3] = {up ? ay + ah : ay, up ? ay + ah : ay, up ? ay : ay + ah};
      r.fillPolygon(xs, ys, 3, false);
    }
    if (i == spec.focused) {
      r.drawRoundedRect(rc.x - ring, rc.y - ring, rc.width + 2 * ring, rc.height + 2 * ring, 2, D(r, 8) + ring, true);
    }
  }
}

void KaftTheme::drawBreadcrumbHeader(const GfxRenderer& r, Rect rect, const char* root, const char* path,
                                     BreadcrumbLayout& layout) const {
  layout.count = 0;
  HeaderBackTapTarget::clear();
  const Band band = drawBand(*this, r, rect);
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
