// Kaft frontlight panel, from the Figma "Frontlight panel" frame. Sizes are
// design pixels (designToLogical); the panel sits under the status row.
#include <BoardConfig.h>
#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/icons/controlCenterIcons.h"
#include "components/icons/statusBarIcons.h"
#include "fontIds.h"

namespace {
constexpr int FONT = UI_10_FONT_ID;
constexpr auto BOLD = EpdFontFamily::BOLD;
constexpr int PLATE_LEVEL = 1;  // #d0cec9 on #dcdad5

int D(const GfxRenderer& r, const int px) { return designToLogical(r, px); }

// A rounded plate in black (`dark`) or the light button gray. Gray frames draw
// black for smooth corners, then tint it to the design's gray.
void plate(const GfxRenderer& r, const Rect& rc, const int radius, const bool left, const bool right,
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
    if (!dark) r.tintGray(rc.x, rc.y, rc.width, rc.height, PLATE_LEVEL);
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

void icon(const GfxRenderer& r, const uint8_t* mask, const Rect& rc, const bool ink) {
  const int s = D(r, 24);
  drawMaskIcon(r, mask, CC_ICON_SRC, CC_ICON_SRC, true, rc.x + (rc.width - s) / 2, rc.y + (rc.height - s) / 2, s, s,
               ink);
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
}  // namespace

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
  const int seam = D(renderer, 2);

  int y = D(renderer, 34) + BoardConfig::ACTIVE.headerOffsetY + gap;
  const bool want[2] = {spec.brightness, spec.warmth};
  for (int i = 0; i < 2; ++i) {
    if (!want[i]) continue;
    const bool toggle = i == 1 || spec.lamp;
    const int group = toggle ? width - h - gap : width;
    layout.minus[i] = Rect(left, y, h, h);
    layout.plus[i] = Rect(left + group - h, y, h, h);
    layout.track[i] = Rect(left + h + seam, y, group - 2 * (h + seam), h);
    layout.toggle[i] = toggle ? Rect(right - h, y, h, h) : Rect();
    y += h + gap;
  }
  if (spec.tileCount > 0) {
    const int n = spec.tileCount;
    for (int i = 0; i < n; ++i) {
      const int x0 = left + (width + gap) * i / n;
      const int x1 = left + (width + gap) * (i + 1) / n - gap;
      layout.tile[i] = Rect(x0, y, x1 - x0, h);
    }
    y += h + gap;
  }
  // The last gap becomes the bottom padding (16 design px, not 8).
  layout.bottom = y - gap + D(renderer, 16);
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

  const uint8_t* const rowIcon[2] = {icon_cc_light_mask, icon_cc_warmth_mask};
  for (int i = 0; i < 2; ++i) {
    if (layout.track[i].width <= 0) continue;
    const auto& tr = layout.track[i];
    plate(renderer, layout.minus[i], radius, true, false, false);
    plate(renderer, tr, radius, false, false, false);
    plate(renderer, layout.plus[i], radius, false, true, false);
    const int fill = tr.width * std::clamp(state.percent[i], 0, 100) / 100;
    if (fill > 0) renderer.fillRect(tr.x, tr.y, fill, tr.height, true);
    trackText(renderer, tr, i == 0 ? tr(STR_BRIGHTNESS) : tr(STR_WARMTH), state.percent[i]);
    icon(renderer, icon_cc_minus_mask, layout.minus[i], true);
    icon(renderer, icon_cc_plus_mask, layout.plus[i], true);
    const auto& tg = layout.toggle[i];
    if (tg.width > 0) {
      // On is the gray plate of the design; off is an outline.
      if (state.toggleOn[i]) {
        plate(renderer, tg, radius, true, true, false);
      } else {
        renderer.drawRoundedRect(tg.x, tg.y, tg.width, tg.height, 2, radius, true);
      }
      icon(renderer, rowIcon[i], tg, true);
    }
  }

  const uint8_t* const orient[4] = {icon_cc_portrait_mask, icon_cc_landscape_mask, icon_cc_portraitInverted_mask,
                                    icon_cc_landscapeInverted_mask};
  const uint8_t* const tileIcon[CC_TILES] = {icon_cc_sleep_mask, icon_cc_moon_mask, icon_cc_restart_mask,
                                             orient[state.orientation & 3],
                                             state.tileOn[CC_TILE_BLUETOOTH] ? icon_bluetooth_mask : icon_bluetoothOff_mask};
  for (int i = 0; i < spec.tileCount; ++i) {
    plate(renderer, layout.tile[i], radius, true, true, state.tileOn[i]);
    icon(renderer, tileIcon[i], layout.tile[i], !state.tileOn[i]);
  }

#if CROSSPOINT_GRAY_UI
  // Everything below the panel gets a 10% black veil.
  if (veil && renderer.isGrayFrame()) {
    renderer.veilGray(0, layout.bottom, W, renderer.getScreenHeight() - layout.bottom, 100);
  }
#else
  (void)veil;
#endif
}
