// Kaft keyboard panel, from the Figma "Keyboard" frame. Keys sit on the
// layout's column grid: a row starts at insetUnits columns and each key spans
// widthUnits, with a 4 design px gap between columns and rows.
#include <FreeInkUI.h>
#include <GfxRenderer.h>

#include <algorithm>
#include <cmath>

#include "KaftTheme.h"
#include "components/MaskIcon.h"
#include "components/icons/kaftIcons.h"
#include "UiFontIds.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {

constexpr int KEY_HEIGHT = 40;    // design px
constexpr int KEY_GAP = 4;        // design px, between columns and rows
constexpr int KEY_RADIUS = 8;     // design px
constexpr int PANEL_PADDING = 8;  // design px
constexpr int ICON_SIZE = 18;     // design px, shift and backspace glyphs
constexpr int BORDER = 2;         // design px, active shift and mode keys
constexpr int CHAR_FONT = UI_KEY_FONT_ID;    // Allo Medium 20 px
constexpr int CONTROL_FONT = UI_10_FONT_ID;  // Allo 15 px; drawn bold for the design's SemiBold

enum class Look : uint8_t { Paper, Gray, Ink };

struct Grid {
  int left;
  int top;
  int width;
  int rowHeight;
  int gap;
  int columns;
};

// Column count the grid divides the panel into: the widest row.
int columnCount(const fui::KeyboardLayout& layout) {
  int columns = 1;
  for (uint8_t r = 0; r < layout.rowCount; ++r) {
    const fui::KeyboardRow& row = layout.rows[r];
    int units = row.insetUnits * 2;
    for (uint8_t k = 0; k < row.count; ++k) {
      units += row.keys[k].widthUnits ? row.keys[k].widthUnits : 1;
    }
    columns = std::max(columns, units);
  }
  return columns;
}

// Rect of `span` columns starting at `startCol` in grid row `row`. Column pitch
// is (width + gap) / columns, so edges are rounded from one fractional origin
// and adjacent keys never drift apart.
Rect cellRect(const Grid& grid, const int row, const int startCol, const int span) {
  const float pitch = static_cast<float>(grid.width + grid.gap) / static_cast<float>(grid.columns);
  const float x0 = static_cast<float>(grid.left) + static_cast<float>(startCol) * pitch;
  const float x1 = x0 + static_cast<float>(span) * pitch - static_cast<float>(grid.gap);
  const int left = static_cast<int>(lroundf(x0));
  const int right = static_cast<int>(lroundf(x1));
  return Rect(left, grid.top + row * (grid.rowHeight + grid.gap), right - left, grid.rowHeight);
}

void fillCap(const GfxRenderer& r, const Rect& rc, const int radius, const Look look) {
  switch (look) {
    case Look::Paper:
      r.fillRoundedRect(rc.x, rc.y, rc.width, rc.height, radius, Color::White);
      break;
    case Look::Gray:
      kaftPlate(r, rc, radius, true, true, false);
      break;
    case Look::Ink:
      r.fillRoundedRect(rc.x, rc.y, rc.width, rc.height, radius, Color::Black);
      break;
  }
}

// Ink ring with paper inside: the 2 px active border.
void drawRing(const GfxRenderer& r, const Rect& rc, const int radius, const int border) {
  r.fillRoundedRect(rc.x, rc.y, rc.width, rc.height, radius, Color::Black);
  r.fillRoundedRect(rc.x + border, rc.y + border, rc.width - 2 * border, rc.height - 2 * border,
                    std::max(0, radius - border), Color::White);
}

void drawLabel(const GfxRenderer& r, const Rect& rc, const char* text, const int font, const bool black,
               const bool bold) {
  if (!text || !*text) return;
  const EpdFontFamily::Style style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const int x = rc.x + (rc.width - r.getTextWidth(font, text, style)) / 2;
  const int y = rc.y + (rc.height - r.getLineHeight(font)) / 2;
  r.drawText(font, x, y, text, black, style);
}

void drawGlyph(const GfxRenderer& r, const Rect& rc, const MaskArt& art, const bool black) {
  const int size = designToLogical(r, ICON_SIZE);
  drawMaskArt(r, art, KAFT_ICON_SRC, rc.x + (rc.width - size) / 2, rc.y + (rc.height - size) / 2, size, black);
}

// What a key shows, before its cap is chosen.
struct Face {
  const char* label = nullptr;
  const MaskArt* glyph = nullptr;
  int font = CHAR_FONT;
  bool bold = true;  // UI_KEY_FONT_ID's Medium weight is its Bold style
  bool active = false;    // ink border (shift, mode)
  bool forceInk = false;  // Done
};

Face faceFor(const fui::KeyboardKey& key, const BaseTheme::KeyboardDrawSpec& spec) {
  Face face;
  face.label = key.label;
  switch (key.kind) {
    case fui::KeyKind::Ok:
      face.label = spec.okLabel ? spec.okLabel : key.label;
      face.font = CONTROL_FONT;
      face.bold = true;
      face.forceInk = true;
      break;
    case fui::KeyKind::Shift:
      face.glyph = key.label ? nullptr : &icon_k_shift;
      face.font = CONTROL_FONT;
      face.bold = true;
      face.active = spec.shiftActive;
      break;
    case fui::KeyKind::Delete:
      face.glyph = &icon_k_backspace;
      break;
    case fui::KeyKind::Mode:
      face.label = spec.modeLabel ? spec.modeLabel : key.label;
      face.font = CONTROL_FONT;
      face.bold = true;
      face.active = spec.modeActive;
      break;
    case fui::KeyKind::Lang:
      face.label = spec.langLabel ? spec.langLabel : key.label;
      face.font = CONTROL_FONT;
      face.bold = true;
      break;
    default:
      break;
  }
  return face;
}

// A touch-down inverts the resting look: ink caps (Done) go paper, paper and gray go ink.
void drawFace(const GfxRenderer& r, const Rect& rc, const int radius, const int border, const Look plain,
              const bool ink, const bool pressed, const Face& face) {
  Look look = (ink || face.forceInk) ? Look::Ink : plain;
  if (pressed) look = look == Look::Ink ? Look::Paper : Look::Ink;
  if (look == Look::Paper && face.active) {
    drawRing(r, rc, radius, border);
  } else {
    fillCap(r, rc, radius, look);
  }
  const bool black = look != Look::Ink;
  if (face.glyph) {
    drawGlyph(r, rc, *face.glyph, black);
  } else {
    drawLabel(r, rc, face.label, face.font, black, face.bold);
  }
}

void addHit(fui::InteractionSink& sink, const Rect& rc, const int overflow, const fui::KeyboardKey& key,
            const uint16_t action, const uint16_t inputMask) {
  fui::Interaction hit;
  hit.rect = fui::Rect{static_cast<int16_t>(rc.x), static_cast<int16_t>(rc.y), static_cast<int16_t>(rc.width),
                       static_cast<int16_t>(rc.height + overflow)};
  hit.action = action;
  hit.value = key.value;
  hit.inputMask = inputMask;
  hit.state = key.enabled ? fui::StateNormal : fui::StateDisabled;
  sink.addInteraction(hit);
}

}  // namespace

int KaftTheme::keyboardPanelHeight(const GfxRenderer& renderer, const int rows) const {
  if (rows <= 0) return 0;
  return 2 * designToLogical(renderer, PANEL_PADDING) + rows * designToLogical(renderer, KEY_HEIGHT) +
         (rows - 1) * designToLogical(renderer, KEY_GAP);
}

void KaftTheme::drawKeyboard(const GfxRenderer& renderer, const fui::Rect& panel, const KeyboardDrawSpec& spec,
                             fui::InteractionSink& interactions) const {
  if (!spec.layout || !spec.layout->rows || spec.layout->rowCount == 0) return;

  const Rect pan(panel.x, panel.y, panel.width, panel.height);
  const int pad = designToLogical(renderer, PANEL_PADDING);
  const int gap = designToLogical(renderer, KEY_GAP);
  const int rowH = designToLogical(renderer, KEY_HEIGHT);
  const int radius = designToLogical(renderer, KEY_RADIUS);
  const int border = designToLogical(renderer, BORDER);
  const int columns = columnCount(*spec.layout);

  kaftGrayFill(renderer, pan.x, pan.y, pan.width, pan.height, KaftShade::placeholder());
  const Grid grid{pan.x + pad, pan.y + pad, pan.width - 2 * pad, rowH, gap, columns};

  int flatIndex = 0;
  for (int row = 0; row < spec.layout->rowCount; ++row) {
    const fui::KeyboardRow& keyRow = spec.layout->rows[row];
    const int overflow = row == spec.layout->rowCount - 1 ? spec.bottomHitOverflow : 0;
    int col = keyRow.insetUnits;
    for (int k = 0; k < keyRow.count; ++k, ++flatIndex) {
      const fui::KeyboardKey& key = keyRow.keys[k];
      const int span = key.widthUnits ? key.widthUnits : 1;
      const Rect rc = cellRect(grid, row, col, span);
      col += span;
      if (key.kind == fui::KeyKind::Disabled) continue;

      // Hit first: stateFor() only reports hits already registered this frame.
      if (spec.mainTouchable) addHit(interactions, rc, overflow, key, spec.keyAction, spec.inputMask);
      const fui::State state = interactions.stateFor(spec.keyAction, key.value, fui::StateNormal);
      const bool ink = spec.selectedIndex == flatIndex || (spec.hasInkValue && key.value == spec.inkValue);
      const bool pressed = fui::hasState(state, fui::StateActive) || key.value == spec.flashValue;
      drawFace(renderer, rc, radius, border, Look::Paper, ink, pressed, faceFor(key, spec));
    }
  }

  // Variant row: full panel width, one row above the panel, same column grid.
  if (spec.accent && spec.accent->rows && spec.accent->rowCount > 0) {
    const fui::KeyboardRow& accentRow = spec.accent->rows[0];
    const int accentHeight = 2 * pad + rowH;
    const Rect accentRect(pan.x, pan.y - accentHeight, pan.width, accentHeight);
    renderer.fillRect(accentRect.x, accentRect.y, accentRect.width, accentRect.height, false);
    const Grid accentGrid{accentRect.x + pad, accentRect.y + pad, accentRect.width - 2 * pad, rowH, gap, columns};
    int col = accentRow.insetUnits;
    for (int k = 0; k < accentRow.count; ++k) {
      const fui::KeyboardKey& key = accentRow.keys[k];
      const int span = key.widthUnits ? key.widthUnits : 1;
      const Rect rc = cellRect(accentGrid, 0, col, span);
      col += span;
      Face face;
      face.label = key.label;
      addHit(interactions, rc, 0, key, spec.keyAction, spec.inputMask);
      const fui::State state = interactions.stateFor(spec.keyAction, key.value, fui::StateNormal);
      drawFace(renderer, rc, radius, border, Look::Gray, spec.accentSelectedIndex == k,
               fui::hasState(state, fui::StateActive), face);
    }
  }
}

// Figma "Rename file" field: a 2 design px ink border, 8 radius, paper inside. The caller passes the box.
void KaftTheme::drawTextField(const GfxRenderer& renderer, const Rect rect, const int /*textWidth*/,
                              const bool /*cursorMode*/, const int /*contentStartX*/,
                              const int /*contentWidth*/) const {
  drawRing(renderer, rect, designToLogical(renderer, KEY_RADIUS), designToLogical(renderer, BORDER));
}

// The 24 design px clear icon, centred in its 40 px touch target (Figma 460:78162).
void KaftTheme::drawTextFieldClear(const GfxRenderer& renderer, const Rect button) const {
  const int icon = designToLogical(renderer, 24);
  drawMaskArt(renderer, icon_k_clear, KAFT_ICON_SRC, button.x + (button.width - icon) / 2,
              button.y + (button.height - icon) / 2, icon, true);
}

// 24 design px radio mark and its label, as on Kaft for KOReader. Button focus is an ink plate.
void KaftTheme::drawTextFieldCheckbox(const GfxRenderer& renderer, const Rect row, const char* label,
                                      const bool checked, const bool selected) const {
  const int font = UI_10_FONT_ID;
  const int icon = designToLogical(renderer, 24);
  const int textX = row.x + designToLogical(renderer, 36);
  const std::string line = renderer.truncatedText(font, label, row.x + row.width - textX, EpdFontFamily::BOLD);
  if (selected) {
    const int pad = designToLogical(renderer, 8);
    const int width = textX - row.x + renderer.getTextWidth(font, line.c_str(), EpdFontFamily::BOLD) + 2 * pad;
    renderer.fillRoundedRect(row.x - pad, row.y, width, row.height, designToLogical(renderer, KEY_RADIUS),
                             Color::Black);
  }
  drawMaskArt(renderer, checked ? icon_k_radioChecked : icon_k_radioUnchecked, KAFT_ICON_SRC, row.x,
              row.y + (row.height - icon) / 2, icon, !selected);
  renderer.drawText(font, textX, row.y + (row.height - renderer.getLineHeight(font)) / 2, line.c_str(), !selected,
                    EpdFontFamily::BOLD);
}

// Allo Regular 14 in text/secondary, centred in the band above the keys.
void KaftTheme::drawKeyboardHint(const GfxRenderer& renderer, const Rect band, const char* text) const {
  const int font = UI_SMALL_FONT_ID;
  const std::string line = renderer.truncatedText(font, text, band.width - 2 * designToLogical(renderer, 16));
  const int w = renderer.getTextWidth(font, line.c_str());
  const int h = renderer.getLineHeight(font);
  const int x = band.x + (band.width - w) / 2;
  const int y = band.y + (band.height - h) / 2;
  renderer.drawText(font, x, y, line.c_str(), true);
#if CROSSPOINT_GRAY_UI
  if (renderer.isGrayFrame()) renderer.tintGray(x, y, w, h, KaftShade::SECONDARY);
#endif
}
