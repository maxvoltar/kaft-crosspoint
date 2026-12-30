#pragma once

#include <cstdint>

class GfxRenderer;

// Draws a 1-bit mask (srcW x srcH, row-major, MSB first) scaled to w x h
// logical pixels at (x, y). `inkIsZero` says which bit value is ink. Boards
// with the 16-level gray UI smooth the edges (GfxRenderer::drawMask); others,
// like the desktop preview, get a plain 50% threshold. `level` >= 0 (0 paper ..
// 15 ink) draws the ink at that gray, as a checker where there are no grays.
void drawMaskIcon(const GfxRenderer& renderer, const uint8_t* bits, int srcW, int srcH, bool inkIsZero, int x, int y,
                  int w, int h, bool black = true, int level = -1);

// Kaft's sizes are fixed in logical units, the ones the 4 Plus uses at its
// uiScale of 1.5. Each board's uiScale is set from its pixel density, so the
// same logical size measures the same in millimetres on every panel.
constexpr float KAFT_REFERENCE_UI_SCALE = 1.5f;

// 4 Plus panel pixels (screen art is exported at that size) to logical units.
int physicalToLogical(const GfxRenderer& renderer, int px);
// Kaft design pixels to logical units. One design pixel is two 4 Plus panel
// pixels (the designs are drawn at half that panel's resolution).
int designToLogical(const GfxRenderer& renderer, int px);
