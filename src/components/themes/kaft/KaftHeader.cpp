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
Band drawBand(const KaftTheme& theme, const GfxRenderer& r, const Rect& rect) {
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
  return Band{rect.x + left + D(r, 16), rect.x + rect.width - right - D(r, 8), bottom - divider - D(r, 12) - height,
              height};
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

void KaftTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                           const bool backButton) const {
  // Short bands (home) and untitled ones keep the shared layout.
  if (!title || rect.height < UITheme::getInstance().getMetrics().headerHeight) {
    BaseTheme::drawHeader(renderer, rect, title, subtitle, backButton);
    return;
  }
  const Band band = drawBand(*this, renderer, rect);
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

  int textRight = band.x1;
  if (subtitle && subtitle[0]) {
    const int w = renderer.getTextWidth(SMALL_FONT_ID, subtitle);
    renderer.drawText(SMALL_FONT_ID, band.x1 - w, band.top + (band.height - renderer.getLineHeight(SMALL_FONT_ID)) / 2,
                      subtitle);
    textRight -= w + D(renderer, 12);
  }
  drawFit(renderer, textX, band.textTop(renderer, TITLE_FONT), title, textRight - textX);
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
