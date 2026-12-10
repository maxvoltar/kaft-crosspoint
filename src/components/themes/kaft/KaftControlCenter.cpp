// Kaft control panel, from the Figma "Frontlight panel" frame. Sizes are
// design pixels (designToLogical); the panel sits under the status row.
#include <BoardConfig.h>
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/icons/controlCenterIcons.h"
#include "components/icons/statusBarIcons.h"
#include "UiFontIds.h"
#include "fontIds.h"

namespace {
constexpr int FONT = UI_10_FONT_ID;
constexpr int SMALL = UI_SMALL_FONT_ID;  // Allo 14 px: Medium tile labels, Regular status lines
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr auto REGULAR = EpdFontFamily::REGULAR;
constexpr int TILE_GRAY_LEVEL = KaftShade::SECONDARY;  // text/secondary: the status line and icon of an off tile
int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

// `ink` false is paper ink on a dark plate; the secondary gray of two-tone icons
// then lands at the same fraction toward the plate (level 6 of 15 either way).
void icon(const GfxRenderer& r, const MaskArt& art, const Rect& rc, const bool ink) {
  const int s = D(r, 24);
  drawMaskArt(r, art, CC_ICON_SRC, rc.x + (rc.width - s) / 2, rc.y + (rc.height - s) / 2, s, ink);
}

void textAt(const GfxRenderer& r, const int x, const Rect& rc, const char* text, const bool ink) {
  r.drawText(FONT, x, rc.y + (rc.height - r.getLineHeight(FONT)) / 2, text, ink, BOLD);
}

// Label and value in a track: ink on the gray, paper over the black fill.
void trackText(const GfxRenderer& r, const Rect& tr, const char* label, const int percent) {
  char value[8];
  snprintf(value, sizeof(value), "%d%%", percent);
  const int pad = D(r, 12);
  const int valueX = tr.x + tr.width - pad - r.getTextWidth(FONT, value, BOLD);
  const int fill = tr.width * std::clamp(percent, 0, 100) / 100;
  const auto clip = r.getClipRect();
  r.setClipRect(tr.x + fill, tr.y, tr.width - fill, tr.height);
  textAt(r, tr.x + pad, tr, label, true);
  textAt(r, valueX, tr, value, true);
  r.setClipRect(tr.x, tr.y, fill, tr.height);
  textAt(r, tr.x + pad, tr, label, false);
  textAt(r, valueX, tr, value, false);
  r.setClipRect(clip[0], clip[1], clip[2], clip[3]);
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
  const int width = r.getTextWidth(SMALL, text, style);
  const int x = box.x + (box.width - width) / 2;
  r.drawText(SMALL, x, y, text, ink, style);
#if CROSSPOINT_GRAY_UI
  if (gray && r.isGrayFrame()) r.tintGray(x, y, width, r.getLineHeight(SMALL), TILE_GRAY_LEVEL);
#else
  (void)gray;
#endif
}
}  // namespace

constexpr int KAFT_PLATE_LEVEL = KaftShade::PLACEHOLDER;  // surface/placeholder on paper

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
    if (!dark) r.tintGray(rc.x, rc.y, rc.width, rc.height, KAFT_PLATE_LEVEL);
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
// status line, centred. Off tiles show the icon and status in the secondary
// gray; on tiles are black with paper ink.
void drawTile(const GfxRenderer& r, const Rect& rc, const int radius, const MaskArt& art, const char* label,
              const char* status, const bool on) {
  kaftPlate(r, rc, radius, true, true, on);
  const int iconSize = D(r, 24);
  const int gap = D(r, 8);
  const int lineH = r.getLineHeight(SMALL);
  const TileLabel lines = splitTileLabel(label);
  const int lineCount = lines.count + (status != nullptr ? 1 : 0);
  const int top = rc.y + (rc.height - (iconSize + gap + lineCount * lineH)) / 2;
  const MaskArt grayIcon{nullptr, nullptr, art.ink};
  icon(r, on ? art : grayIcon, Rect(rc.x, top, rc.width, iconSize), !on);

  int y = top + iconSize + gap;
  for (int i = 0; i < lines.count; ++i) {
    centredText(r, rc, y, lines.line[i], !on, BOLD, false);
    y += lineH;
  }
  if (status != nullptr) centredText(r, rc, y, status, !on, REGULAR, !on);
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
    // Square tiles in a three-across slot grid; a missing Bluetooth tile
    // leaves the grid short, not stretched.
    const int side = (width - 2 * gap) / 3;
    for (int i = 0; i < spec.tileCount; ++i) {
      layout.tile[i] = Rect(left + i * (side + gap), y, side, side);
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

  const MaskArt rowIcon[2] = {icon_cc_light, icon_cc_warmth};
  for (int i = 0; i < 2; ++i) {
    if (layout.track[i].width <= 0) continue;
    const auto& tr = layout.track[i];
    kaftPlate(renderer, layout.minus[i], radius, true, false, false);
    kaftPlate(renderer, tr, radius, false, false, false);
    kaftPlate(renderer, layout.plus[i], radius, false, true, false);
    const int fill = tr.width * std::clamp(state.percent[i], 0, 100) / 100;
    if (fill > 0) renderer.fillRect(tr.x, tr.y, fill, tr.height, true);
    trackText(renderer, tr, i == 0 ? tr(STR_BRIGHTNESS) : tr(STR_WARMTH), state.percent[i]);
    icon(renderer, icon_cc_minus, layout.minus[i], true);
    icon(renderer, icon_cc_plus, layout.plus[i], true);
    const auto& tg = layout.toggle[i];
    if (tg.width > 0) {
      // On: black plate, paper icon. Off: the gray plate, like the tiles.
      kaftPlate(renderer, tg, radius, true, true, state.toggleOn[i]);
      icon(renderer, rowIcon[i], tg, !state.toggleOn[i]);
    }
  }

  const char* labels[CC_TILES] = {tr(STR_SLEEP_DEVICE), tr(STR_INVERT_COLORS), tr(STR_BLUETOOTH)};
  const MaskArt tileIcon[CC_TILES] = {icon_cc_sleep, icon_cc_inverted, icon_bluetooth};
  for (int i = 0; i < spec.tileCount; ++i) {
    const bool on = state.tileOn[i];
    const char* status = nullptr;
    if (i == CC_TILE_BLUETOOTH) status = on ? tr(STR_ENABLED) : tr(STR_DISABLED);
    drawTile(renderer, layout.tile[i], radius, tileIcon[i], labels[i], status, on);
  }

#if CROSSPOINT_GRAY_UI
  // Everything below the panel gets a light black veil. The design says 10%,
  // but that is gray level 2, which the panel reaches by way of near black.
  // 20% is level 3: about the same on the glass (measured lightness 85 against
  // 87 of 100) with half the push toward black.
  if (veil && renderer.isGrayFrame()) {
    renderer.veilGray(0, layout.bottom, W, renderer.getScreenHeight() - layout.bottom, 200);
  }
#else
  (void)veil;
#endif
}
