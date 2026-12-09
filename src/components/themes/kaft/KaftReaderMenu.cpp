// Kaft reader menu pieces (see KaftReaderMenu.h). Sizes are design pixels
// through designToLogical; text uses the bundled UI faces, bold for the
// design's Medium and SemiBold weights.
#include <GfxRenderer.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "KaftReaderMenu.h"
#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/icons/controlCenterIcons.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

namespace {
constexpr int LABEL_FONT = UI_10_FONT_ID;   // 15/20 SemiBold rows and buttons
constexpr int TITLE_FONT = UI_12_FONT_ID;   // 18/24 SemiBold sub-header
constexpr int SMALL = SMALL_FONT_ID;        // 14/18 tile labels
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr auto REGULAR = EpdFontFamily::REGULAR;

constexpr int PAD = 16;
constexpr int ROW_H = 56;
constexpr int SUB_H = 56;   // 8 + 40 back button + 8
constexpr int PLATE_RADIUS = 8;
constexpr int SECONDARY_LEVEL = 10;  // #5c5b59
constexpr int DIVIDER_LEVEL = 3;     // #b8b6b2
constexpr int DISABLED_LEVEL = 6;
constexpr int SLIDER_H = 72;         // 16 + 40 + 16, plus the divider inside the row
constexpr int SLIDER_BUTTON = 40;
constexpr int SLIDER_GAP = 2;
constexpr int SLIDER_RADIUS = 2;
constexpr int SLIDER_THUMB_MIN = 33;  // the 0% fill is this wide, so the thumb label fits

// Text drawn in ink, then lightened to `level` in gray frames (the gray is in
// the tint, the same way the Kaft subtitles are drawn).
void levelText(const GfxRenderer& r, const int font, const int x, const int y, const char* text, const int level,
               const EpdFontFamily::Style style) {
  r.drawText(font, x, y, text, true, style);
#if CROSSPOINT_GRAY_UI
  if (level > 0 && r.isGrayFrame()) r.tintGray(x, y, r.getTextWidth(font, text, style), r.getLineHeight(font), level);
#else
  (void)level;
#endif
}

void centredY(const GfxRenderer& r, const int font, const Rect& rc, const int x, const char* text, const int level,
              const EpdFontFamily::Style style) {
  levelText(r, font, x, rc.y + (rc.height - r.getLineHeight(font)) / 2, text, level, style);
}

// Up to two wrapped lines in fixed buffers: the paint path does not allocate.
struct TileLines {
  char line[2][48];
  int count = 0;
};

// Greedy wrap at spaces: the first line takes the most whole words that fit.
// A word wider than the tile is cut by characters. Text past line two is dropped.
TileLines wrapTileLabel(const GfxRenderer& r, const char* text, const int maxW, const EpdFontFamily::Style style) {
  TileLines out;
  const size_t n = strlen(text);
  if (n == 0) return out;
  char probe[sizeof(out.line[0])];
  size_t best = 0;
  for (size_t i = 1; i <= n && i < sizeof(probe); ++i) {
    if (i < n && text[i] != ' ') continue;
    memcpy(probe, text, i);
    probe[i] = '\0';
    if (r.getTextWidth(SMALL, probe, style) > maxW) break;
    best = i;
  }
  // First word wider than the tile: take the longest prefix that fits, never splitting a UTF-8 sequence.
  if (best == 0) {
    for (size_t i = 1; i <= n && i < sizeof(probe); ++i) {
      if (i < n && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
      memcpy(probe, text, i);
      probe[i] = '\0';
      if (best != 0 && r.getTextWidth(SMALL, probe, style) > maxW) break;
      best = i;  // the first character is always kept
    }
  }
  snprintf(out.line[0], sizeof(out.line[0]), "%.*s", static_cast<int>(best), text);
  out.count = 1;
  size_t rest = best;
  while (rest < n && text[rest] == ' ') ++rest;
  if (rest < n) {
    snprintf(out.line[1], sizeof(out.line[1]), "%s", text + rest);
    out.count = 2;
  }
  return out;
}

// The art is drawn 24 design px, centred in `slot`.
void icon(const GfxRenderer& r, const MaskArt& art, const Rect& slot, const int level) {
  const int s = kaftReaderPx(r, 24);
  const int x = slot.x + (slot.width - s) / 2;
  const int y = slot.y + (slot.height - s) / 2;
  drawMaskArt(r, art, KAFT_ICON_SRC, x, y, s, true);
#if CROSSPOINT_GRAY_UI
  if (level > 0 && r.isGrayFrame()) r.tintGray(x, y, s, s, level);
#else
  (void)level;
#endif
}
}  // namespace

int kaftReaderPx(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

void kaftReaderVeil(const GfxRenderer& r, const int bottom) {
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame() && bottom > 0) r.veilGray(0, 0, r.getScreenWidth(), bottom, 300);
#else
  (void)r;
  (void)bottom;
#endif
}

void kaftReaderPaper(const GfxRenderer& r, const Rect& rc) { r.fillRect(rc.x, rc.y, rc.width, rc.height, false); }

void kaftReaderTile(const GfxRenderer& r, const Rect& rc, const MaskArt* art, const char* label, const char* sub) {
  const int radius = kaftReaderPx(r, PLATE_RADIUS);
  kaftPlate(r, rc, radius, true, true, false);
  const int textW = rc.width - 2 * kaftReaderPx(r, 8);
  const TileLines labelLines = wrapTileLabel(r, label, textW, BOLD);
  const bool hasSub = sub && *sub;
  const TileLines subLines = hasSub ? wrapTileLabel(r, sub, textW, REGULAR) : TileLines{};
  const int subCount = hasSub ? 1 : 0;
  const int lh = r.getLineHeight(SMALL);
  const int iconSize = kaftReaderPx(r, 24);
  const int gap = kaftReaderPx(r, 8);
  const int contentH = iconSize + gap + (labelLines.count + subCount) * lh;
  int y = rc.y + (rc.height - contentH) / 2;
  if (art) icon(r, *art, Rect(rc.x, y, rc.width, iconSize), 0);
  y += iconSize + gap;
  for (int i = 0; i < labelLines.count; ++i) {
    const char* line = labelLines.line[i];
    r.drawText(SMALL, rc.x + (rc.width - r.getTextWidth(SMALL, line, BOLD)) / 2, y, line, true, BOLD);
    y += lh;
  }
  if (hasSub) {
    const char* line = subLines.line[0];
    const int x = rc.x + (rc.width - r.getTextWidth(SMALL, line, REGULAR)) / 2;
    levelText(r, SMALL, x, y, line, SECONDARY_LEVEL, REGULAR);
  }
}

int kaftReaderSubHeaderHeight(const GfxRenderer& r) { return kaftReaderPx(r, SUB_H); }

Rect kaftReaderBackRect(const GfxRenderer& r, const Rect& header) {
  const int inset = kaftReaderPx(r, 8);
  const int size = kaftReaderPx(r, 40);
  return Rect(header.x + inset, header.y + (header.height - size) / 2, size, size);
}

void kaftReaderSubHeader(const GfxRenderer& r, const Rect& rc, const char* title, const char* value) {
  const Rect back = kaftReaderBackRect(r, rc);
  icon(r, icon_k_chevronLeft, back, 0);
  const int divider = std::max(1, kaftReaderPx(r, 1));
  const Rect text(rc.x, rc.y, rc.width, rc.height - divider);
  const int textX = back.x + back.width + kaftReaderPx(r, 8);
  centredY(r, TITLE_FONT, text, textX, title, 0, BOLD);
  if (value && *value) {
    const int w = r.getTextWidth(TITLE_FONT, value, BOLD);
    centredY(r, TITLE_FONT, text, rc.x + rc.width - kaftReaderPx(r, 12) - w, value, SECONDARY_LEVEL, BOLD);
  }
  kaftGrayFill(r, rc.x, rc.y + rc.height - divider, rc.width, divider, DIVIDER_LEVEL);
}

int kaftReaderSliderHeight(const GfxRenderer& r) { return kaftReaderPx(r, SLIDER_H); }

void kaftReaderSliderRects(const GfxRenderer& r, const Rect& rc, Rect& minus, Rect& track, Rect& plus) {
  const int pad = kaftReaderPx(r, PAD);
  const int btn = kaftReaderPx(r, SLIDER_BUTTON);
  const int gap = kaftReaderPx(r, SLIDER_GAP);
  const int top = rc.y + pad;
  const int left = rc.x + pad;
  const int right = rc.x + rc.width - pad;
  minus = Rect(left, top, btn, btn);
  plus = Rect(right - btn, top, btn, btn);
  track = Rect(left + btn + gap, top, (right - btn - gap) - (left + btn + gap), btn);
}

// Track: the value's fill is dark, with the value on it (paper ink) and 100% on
// the empty part (ink), the same split the frontlight slider uses.
void kaftReaderSlider(const GfxRenderer& r, const Rect& rc, const int value, const bool divider) {
  Rect minus, track, plus;
  kaftReaderSliderRects(r, rc, minus, track, plus);
  const int radius = kaftReaderPx(r, SLIDER_RADIUS);
  kaftPlate(r, minus, radius, true, false, false);
  kaftPlate(r, track, radius, false, false, false);
  kaftPlate(r, plus, radius, false, true, false);
  icon(r, icon_cc_minus, minus, 0);
  icon(r, icon_cc_plus, plus, 0);

  const int v = std::clamp(value, 0, 100);
  const int fill = std::min(track.width, std::max(kaftReaderPx(r, SLIDER_THUMB_MIN), track.width * v / 100));
  char current[8];
  snprintf(current, sizeof(current), "%d%%", v);
  const int pad = kaftReaderPx(r, 12);
  const int lineH = r.getLineHeight(SMALL);
  const int ty = track.y + (track.height - lineH) / 2;
  const int endX = track.x + track.width - pad - r.getTextWidth(SMALL, "100%", BOLD);
  const int curX = track.x + pad;

  r.fillRect(track.x, track.y, fill, track.height, true);
  if (fill < track.width) {
    // Empty part: 100% ink, the value only if it is not in the fill.
    const auto clip = r.getClipRect();
    r.setClipRect(track.x + fill, track.y, track.width - fill, track.height);
    r.drawText(SMALL, endX, ty, "100%", true, BOLD);
    r.drawText(SMALL, curX, ty, current, true, BOLD);
    r.setClipRect(track.x, track.y, fill, track.height);
    r.drawText(SMALL, curX, ty, current, false, BOLD);
    r.setClipRect(clip[0], clip[1], clip[2], clip[3]);
  } else {
    r.drawText(SMALL, curX, ty, current, false, BOLD);
  }

  if (divider) {
    const int line = std::max(1, kaftReaderPx(r, 1));
    kaftGrayFill(r, rc.x, rc.y + rc.height - line, rc.width, line, DIVIDER_LEVEL);
  }
}

int kaftReaderRowHeight(const GfxRenderer& r) { return kaftReaderPx(r, ROW_H); }

void kaftReaderRow(const GfxRenderer& r, const Rect& rc, const char* label, const char* value, const bool divider) {
  const int pad = kaftReaderPx(r, PAD);
  const int line = std::max(1, kaftReaderPx(r, 1));
  const int body = rc.height - (divider ? line : 0);
  const Rect text(rc.x, rc.y, rc.width, body);
  centredY(r, LABEL_FONT, text, rc.x + pad, label, 0, BOLD);
  if (value && *value) {
    const int w = r.getTextWidth(LABEL_FONT, value, BOLD);
    centredY(r, LABEL_FONT, text, rc.x + rc.width - pad - w, value, SECONDARY_LEVEL, BOLD);
  }
  if (divider) kaftGrayFill(r, rc.x, rc.y + body, rc.width, line, DIVIDER_LEVEL);
}

Rect kaftReaderToggleRect(const GfxRenderer& r, const Rect& row) {
  const int w = kaftReaderPx(r, 40);
  const int h = kaftReaderPx(r, 24);
  return Rect(row.x + row.width - kaftReaderPx(r, PAD) - w, row.y + (row.height - h) / 2, w, h);
}

void kaftReaderToggle(const GfxRenderer& r, const Rect& rc, const bool on) {
  const int radius = rc.height / 2;
  kaftPlate(r, rc, radius, true, true, on);
  const int knob = rc.height - 2 * kaftReaderPx(r, 3);
  const int inset = kaftReaderPx(r, 3);
  // On: light knob at the right on the dark pill. Off: dark knob at the left on the light pill.
  const int kx = on ? rc.x + rc.width - inset - knob : rc.x + inset;
  r.fillRoundedRect(kx, rc.y + inset, knob, knob, knob / 2, on ? Color::White : Color::Black);
}

void kaftReaderRadioRow(const GfxRenderer& r, const Rect& rc, const char* label, const bool checked,
                        const bool divider) {
  const int pad = kaftReaderPx(r, PAD);
  const int line = std::max(1, kaftReaderPx(r, 1));
  const int body = rc.height - (divider ? line : 0);
  const int size = kaftReaderPx(r, 24);
  const int ry = rc.y + (body - size) / 2;
  if (checked) {
    r.fillRoundedRect(rc.x + pad, ry, size, size, size / 2, Color::Black);
    const int dot = kaftReaderPx(r, 8);
    r.fillRoundedRect(rc.x + pad + (size - dot) / 2, ry + (size - dot) / 2, dot, dot, dot / 2, Color::White);
  } else {
    r.drawRoundedRect(rc.x + pad, ry, size, size, std::max(1, kaftReaderPx(r, 2)), size / 2, true);
  }
  centredY(r, LABEL_FONT, Rect(rc.x, rc.y, rc.width, body), rc.x + pad + size + kaftReaderPx(r, 12), label, 0, BOLD);
  if (divider) kaftGrayFill(r, rc.x, rc.y + body, rc.width, line, DIVIDER_LEVEL);
}

Rect kaftReaderPagerPrevRect(const GfxRenderer& r, const Rect& pager) {
  return Rect(pager.x, pager.y, kaftReaderPx(r, 40), pager.height);
}

Rect kaftReaderPagerNextRect(const GfxRenderer& r, const Rect& pager) {
  const int w = kaftReaderPx(r, 40);
  return Rect(pager.x + pager.width - w, pager.y, w, pager.height);
}

void kaftReaderPager(const GfxRenderer& r, const Rect& rc, const char* text, const bool prevEnabled,
                     const bool nextEnabled) {
  kaftPlate(r, rc, kaftReaderPx(r, PLATE_RADIUS), true, true, false);
  const Rect prev = kaftReaderPagerPrevRect(r, rc);
  const Rect next = kaftReaderPagerNextRect(r, rc);
  // Previous and next chevrons: the arrow-left and chevron-right art.
  icon(r, icon_k_arrowLeft, prev, prevEnabled ? 0 : DISABLED_LEVEL);
  icon(r, icon_k_chevronRight, next, nextEnabled ? 0 : DISABLED_LEVEL);
  const int w = r.getTextWidth(LABEL_FONT, text, BOLD);
  centredY(r, LABEL_FONT, rc, rc.x + (rc.width - w) / 2, text, 0, BOLD);
}

void kaftReaderButton(const GfxRenderer& r, const Rect& rc, const MaskArt* art, const char* label) {
  kaftPlate(r, rc, kaftReaderPx(r, PLATE_RADIUS), true, true, false);
  const int size = kaftReaderPx(r, 24);
  const int gap = kaftReaderPx(r, 8);
  const int textW = r.getTextWidth(LABEL_FONT, label, BOLD);
  const int total = (art ? size + gap : 0) + textW;
  int x = rc.x + (rc.width - total) / 2;
  if (art) {
    icon(r, *art, Rect(x, rc.y, size, rc.height), 0);
    x += size + gap;
  }
  centredY(r, LABEL_FONT, rc, x, label, 0, BOLD);
}

void kaftReaderFocus(const GfxRenderer& r, const Rect& rc) {
  r.drawRoundedRect(rc.x, rc.y, rc.width, rc.height, std::max(1, kaftReaderPx(r, 2)), kaftReaderPx(r, PLATE_RADIUS),
                    true);
}
