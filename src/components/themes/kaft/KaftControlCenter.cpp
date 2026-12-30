// Kaft control panel, from the Figma "Frontlight panel" frame. Sizes are
// design pixels (designToLogical); the panel sits under the status row.
#include <BoardConfig.h>
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "CrossPointSettings.h"
#include "KaftTheme.h"
#include "UiFontIds.h"
#include "components/MaskIcon.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"
#include "util/LightSteps.h"

namespace {
constexpr int FONT = UI_10_FONT_ID;
constexpr int SMALL = UI_SMALL_FONT_ID;     // Allo 14 px Medium: a track label too wide for FONT
constexpr int TILE_FONT = UI_TILE_FONT_ID;  // Allo 14 px, the weight of the reader menu's tiles
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int TILE_GRAY_LEVEL = KaftShade::SECONDARY;  // text/secondary: the status line of an off tile
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

// `ink` false is paper ink on a dark plate; the secondary gray of two-tone icons
// then lands at the same fraction toward the plate (level 6 of 15 either way).
void icon(const GfxRenderer& r, const IconArt& art, const Rect& rc, const bool ink) {
  const int s = D(r, 24);
  drawIconArt(r, art, rc.x + (rc.width - s) / 2, rc.y + (rc.height - s) / 2, s, ink);
}

// A single-layer icon at a flat gray level (the disabled minus and plus).
void iconLevel(const GfxRenderer& r, const IconArt& art, const Rect& rc, const int level) {
  const int s = D(r, 24);
  drawIconGlyph(r, art.ink, rc.x + (rc.width - s) / 2, rc.y + (rc.height - s) / 2, s, true, level);
}

void textAt(const GfxRenderer& r, const int font, const int x, const Rect& rc, const char* text, const bool ink) {
  r.drawText(font, x, rc.y + (rc.height - r.getLineHeight(font)) / 2, text, ink, BOLD);
}

constexpr int TRACK_PAD = 12;  // design px, both sides of a track

// The label and value of a track in the tile size where they would touch at full size, which "Auto
// warmth" does on the X4 Pro. Measured with the widest value, so a drag never changes the size.
int trackFont(const GfxRenderer& r, const Rect& tr, const char* label) {
  const int text = r.getTextWidth(FONT, label, BOLD) + r.getTextWidth(FONT, "100%", BOLD);
  return text + D(r, 2 * TRACK_PAD + 8) > tr.width ? SMALL : FONT;
}

// Disabled warmth row (auto warmth on). Figma 269:61240: the track fill is fill/track (#acaaa7,
// level 5), the minus and plus icon/tertiary. Label and value are text/secondary, not the design's
// text/primary, which made the row look switched on.
#if CROSSPOINT_GRAY_UI_4TONE
constexpr int DISABLED_FILL_LEVEL = KaftShade::SECONDARY;
int disabledIconLevel() { return KaftShade::SECONDARY; }  // icon/tertiary is the plate's own gray in four tones
#else
constexpr int DISABLED_FILL_LEVEL = 5;
// icon/tertiary; one step stronger at night, where the plate is a middle gray
int disabledIconLevel() { return display.isInverted() ? KaftShade::SECONDARY : KaftShade::TERTIARY; }
#endif

// A flat gray block: black, then tinted (the plate way); a dither where there are no grays.
void grayBlock(const GfxRenderer& r, const int x, const int y, const int w, const int h, const int level) {
  if (w <= 0 || h <= 0) return;
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    r.fillRect(x, y, w, h, true);
    r.tintGray(x, y, w, h, level);
    return;
  }
#else
  (void)level;
#endif
  r.fillRectDither(x, y, w, h, Color::LightGray);
}

// The label, cut with an ellipsis 4 design px before the value (Scale XL).
std::string trackLabel(const GfxRenderer& r, const Rect& tr, const int font, const char* label, const int valueX) {
  return r.truncatedText(font, label, valueX - D(r, 4) - (tr.x + D(r, TRACK_PAD)), BOLD);
}

// Label and value in a track: ink on the gray, paper over the black fill.
void trackText(const GfxRenderer& r, const Rect& tr, const char* label, const char* value, const int fill) {
  const int pad = D(r, TRACK_PAD);
  const int font = trackFont(r, tr, label);
  const int valueX = tr.x + tr.width - pad - r.getTextWidth(font, value, BOLD);
  const std::string shown = trackLabel(r, tr, font, label, valueX);
  const auto clip = r.getClipRect();
  r.setClipRect(tr.x + fill, tr.y, tr.width - fill, tr.height);
  textAt(r, font, tr.x + pad, tr, shown.c_str(), true);
  textAt(r, font, valueX, tr, value, true);
  r.setClipRect(tr.x, tr.y, fill, tr.height);
  textAt(r, font, tr.x + pad, tr, shown.c_str(), false);
  textAt(r, font, valueX, tr, value, false);
  r.setClipRect(clip[0], clip[1], clip[2], clip[3]);
}

// The same, disabled: the fill in fill/track gray, label and value in text/secondary on both sides of it.
void disabledTrack(const GfxRenderer& r, const Rect& tr, const char* label, const char* value, const int fill) {
#if CROSSPOINT_GRAY_UI_4TONE
  grayBlock(r, tr.x, tr.y, fill, tr.height, DISABLED_FILL_LEVEL);
  trackText(r, tr, label, value, fill);  // the four-tone fill is dark, so its text turns to paper
#else
#if CROSSPOINT_GRAY_UI
  const bool gray = r.isGrayFrame();
#else
  constexpr bool gray = false;
#endif
  // The gray of the text scales the whole track by 10/15, so the grays under it start 3/2 as dark.
  grayBlock(r, tr.x, tr.y, fill, tr.height, gray ? DISABLED_FILL_LEVEL * 3 / 2 : DISABLED_FILL_LEVEL);
  if (gray) grayBlock(r, tr.x + fill, tr.y, tr.width - fill, tr.height, KaftShade::placeholder() * 3 / 2);
  const int pad = D(r, TRACK_PAD);
  const int font = trackFont(r, tr, label);
  const int valueX = tr.x + tr.width - pad - r.getTextWidth(font, value, BOLD);
  textAt(r, font, tr.x + pad, tr, trackLabel(r, tr, font, label, valueX).c_str(), true);
  textAt(r, font, valueX, tr, value, true);
#if CROSSPOINT_GRAY_UI
  if (gray) r.tintGray(tr.x, tr.y, tr.width, tr.height, KaftShade::SECONDARY);
#endif
#endif
}

// A tile label of up to two lines: the break falls after the first word.
struct TileLabel {
  char line[2][40];
  int count = 1;
};

TileLabel splitTileLabel(const char* text) {
  TileLabel out;
  const char* space = strchr(text, ' ');
  // One word, or a first word too long for the buffer: a single line.
  if (space == nullptr || static_cast<size_t>(space - text) >= sizeof(out.line[0])) {
    snprintf(out.line[0], sizeof(out.line[0]), "%s", text);
    return out;
  }
  const size_t head = static_cast<size_t>(space - text);
  memcpy(out.line[0], text, head);
  out.line[0][head] = '\0';
  snprintf(out.line[1], sizeof(out.line[1]), "%s", space + 1);
  out.count = 2;
  return out;
}

// One line of tile text, centred in the tile. `gray` tints it to the secondary gray.
void centredText(const GfxRenderer& r, const Rect& box, const int y, const char* text, const bool ink,
                 const EpdFontFamily::Style style, const bool gray) {
  const std::string fitted = r.truncatedText(TILE_FONT, text, box.width - 2 * D(r, 4), style);
  const int width = r.getTextWidth(TILE_FONT, fitted.c_str(), style);
  const int x = box.x + (box.width - width) / 2;
  r.drawText(TILE_FONT, x, y, fitted.c_str(), ink, style);
#if CROSSPOINT_GRAY_UI
  if (gray && r.isGrayFrame()) r.tintGray(x, y, width, r.getLineHeight(TILE_FONT), TILE_GRAY_LEVEL);
#else
  (void)gray;
#endif
}
}  // namespace

// A rounded plate in black (`dark`) or the light button gray. Gray frames draw
// black for smooth corners, then tint it to the design's gray.
void kaftPlate(const GfxRenderer& r, const Rect& rc, const int radius, const bool left, const bool right,
               const bool dark) {
  if (rc.width <= 0) return;
  const bool round = left || right;
#if CROSSPOINT_GRAY_UI
  if (r.isGrayFrame()) {
    if (round) {
      r.fillRoundedRect(rc.x, rc.y, rc.width, rc.height, radius, left, right, left, right, Color::Black);
    } else {
      r.fillRect(rc.x, rc.y, rc.width, rc.height, true);
    }
    if (!dark) r.tintGray(rc.x, rc.y, rc.width, rc.height, KaftShade::placeholder());
    return;
  }
#endif
  const Color color = dark ? Color::Black : Color::LightGray;
  if (round) {
    r.fillRoundedRect(rc.x, rc.y, rc.width, rc.height, radius, left, right, left, right, color);
  } else {
    r.fillRectDither(rc.x, rc.y, rc.width, rc.height, color);
  }
}

// A quick-setting tile: icon, then the label (one or two lines) and an optional
// status line, centred. Off tiles are light with a black icon and label, and the
// status in the secondary gray; on tiles are black with paper ink.
void drawTile(const GfxRenderer& r, const Rect& rc, const int radius, const IconArt& art, const char* label,
              const char* status, const bool on) {
  kaftPlate(r, rc, radius, true, true, on);
  const int iconSize = D(r, 24);
  const int lineH = r.getLineHeight(TILE_FONT);
  const TileLabel lines = splitTileLabel(label);
  const int lineCount = lines.count + (status != nullptr ? 1 : 0);
  // A short tile (Scale XL) takes from the gap first, like the reader menu's.
  const int gap = std::clamp(rc.height - iconSize - lineCount * lineH - 2 * D(r, 4), 0, D(r, 8));
  const int top = rc.y + (rc.height - (iconSize + gap + lineCount * lineH)) / 2;
  icon(r, art, Rect(rc.x, top, rc.width, iconSize), !on);

  int y = top + iconSize + gap;
  for (int i = 0; i < lines.count; ++i) {
    centredText(r, rc, y, lines.line[i], !on, BOLD, false);
    y += lineH;
  }
  if (status != nullptr) centredText(r, rc, y, status, !on, BOLD, !on);
}

void KaftTheme::layoutControlCenter(const GfxRenderer& renderer, const ControlCenterSpec& spec,
                                    ControlCenterLayout& layout) const {
  layout = ControlCenterLayout();
  int t, rt, b, l;
  renderer.getOrientedViewableTRBL(&t, &rt, &b, &l);
  const int left = l + D(renderer, 16);
  const int right = renderer.getScreenWidth() - rt - D(renderer, 16);
  const int width = right - left;
  const int h = D(renderer, 40);
  const int gap = D(renderer, 8);
  const int rowGap = D(renderer, 8);  // Figma 269:61240: rows at 8, 56, 104
  const int seam = D(renderer, 2);

  int y = D(renderer, 50) + BoardConfig::ACTIVE.headerOffsetY;  // directly under the status bar
  const bool want[2] = {spec.brightness, spec.warmth};
  for (int i = 0; i < 2; ++i) {
    if (!want[i]) continue;
    const bool toggle = i == 1 || spec.lamp;
    const int group = toggle ? width - h - gap : width;
    layout.minus[i] = Rect(left, y, h, h);
    layout.plus[i] = Rect(left + group - h, y, h, h);
    layout.track[i] = Rect(left + h + seam, y, group - 2 * (h + seam), h);
    layout.toggle[i] = toggle ? Rect(right - h, y, h, h) : Rect();
    y += h + rowGap;
  }
  if (spec.tileCount > 0) {
    // Tiles as tall as a third of the row; without Bluetooth the other two stretch to fill it
    // (Figma comment on the auto warmth panel, 17 Dec).
    const int side = (width - 2 * gap) / 3;
    const int tileW = (width - (spec.tileCount - 1) * gap) / spec.tileCount;
    for (int i = 0; i < spec.tileCount; ++i) {
      layout.tile[i] = Rect(left + i * (tileW + gap), y, tileW, side);
    }
    y += side + rowGap;
  }
  // The last gap becomes the bottom padding (16 design px).
  layout.bottom = y - rowGap + D(renderer, 16);
}

void KaftTheme::drawControlCenter(GfxRenderer& renderer, const ControlCenterSpec& spec,
                                  const ControlCenterLayout& layout, const ControlCenterState& state,
                                  const bool veil) const {
  const int W = renderer.getScreenWidth();
  const int radius = D(renderer, 8);
  renderer.fillRect(0, 0, W, layout.bottom, false);

  // The status row, where the screens underneath draw theirs.
  {
    int t, r, b, l;
    renderer.getOrientedViewableTRBL(&t, &r, &b, &l);
    const int strip = headerStatusRowStrip();
    const int top = HEADER_STATUS_TOP + BoardConfig::ACTIVE.headerOffsetY;
    drawHeaderStatusRow(renderer, freeink::ui::Rect{static_cast<int16_t>(l), static_cast<int16_t>(top),
                                                    static_cast<int16_t>(W - l - r), static_cast<int16_t>(strip)});
  }

  const IconArt rowIcon[2] = {icon_cc_light, icon_cc_warmth};
  for (int i = 0; i < 2; ++i) {
    if (layout.track[i].width <= 0) continue;
    const auto& tr = layout.track[i];
    kaftPlate(renderer, layout.minus[i], radius, true, false, false);
    kaftPlate(renderer, tr, radius, false, false, false);
    kaftPlate(renderer, layout.plus[i], radius, false, true, false);
    const bool locked = i == 1 && state.autoWarmth;
    const int percent = std::clamp(state.percent[i], 0, 100);
    char value[8];
    if (i == 0) {
      snprintf(value, sizeof(value), "%d%%", percent);
    } else {
      lightsteps::warmthText(value, sizeof(value), percent);
    }
    const int fill = tr.width * (i == 0 ? lightsteps::brightnessPermille(percent) : percent * 10) / 1000;
    if (locked) {
      disabledTrack(renderer, tr, tr(STR_AUTO_WARMTH), value, fill);
      iconLevel(renderer, icon_cc_minus, layout.minus[i], disabledIconLevel());
      iconLevel(renderer, icon_cc_plus, layout.plus[i], disabledIconLevel());
    } else {
      if (fill > 0) renderer.fillRect(tr.x, tr.y, fill, tr.height, true);
      trackText(renderer, tr, i == 0 ? tr(STR_BRIGHTNESS) : tr(STR_WARMTH), value, fill);
      icon(renderer, icon_cc_minus, layout.minus[i], true);
      icon(renderer, icon_cc_plus, layout.plus[i], true);
    }
    const auto& tg = layout.toggle[i];
    if (tg.width > 0) {
      // On: black plate, paper icon. Off: the gray plate, like the tiles. Auto warmth: the gray
      // plate with the auto warmth icon.
      const bool on = state.toggleOn[i] && !locked;
      kaftPlate(renderer, tg, radius, true, true, on);
      icon(renderer, locked ? icon_cc_autoWarmth : rowIcon[i], tg, !on);
    }
  }

  const char* labels[CC_TILES] = {tr(STR_SLEEP_DEVICE), tr(STR_INVERT_COLORS), tr(STR_BLUETOOTH)};
  const IconArt tileIcon[CC_TILES] = {icon_cc_sleep, icon_cc_inverted, icon_bluetooth};
  for (int i = 0; i < spec.tileCount; ++i) {
    const bool on = state.tileOn[i];
    const char* status = nullptr;
    if (i == CC_TILE_BLUETOOTH) status = on ? tr(STR_ENABLED) : tr(STR_DISABLED);
    drawTile(renderer, layout.tile[i], radius, tileIcon[i], labels[i], status, on);
  }

  // Everything below the panel is dimmed with the same dots as behind the
  // reader menu and the sheets, with no gray pass.
  if (veil) renderer.veilDots(0, layout.bottom, W, renderer.getScreenHeight() - layout.bottom);
}
