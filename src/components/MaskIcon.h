#pragma once

#include <cstdint>

class GfxRenderer;

// Draws a 1-bit mask (srcW x srcH, row-major, MSB first) scaled to w x h
// logical pixels at (x, y). `inkIsZero` says which bit value is ink. Boards
// with the 16-level gray UI smooth the edges (GfxRenderer::drawMask); others,
// like the desktop preview, get a plain 50% threshold.
void drawMaskIcon(const GfxRenderer& renderer, const uint8_t* bits, int srcW, int srcH, bool inkIsZero, int x, int y,
                  int w, int h, bool black = true);

// Physical panel pixels to logical units (rounded).
int physicalToLogical(const GfxRenderer& renderer, int px);
// Kaft design pixels to logical units. One design pixel is two physical pixels
// (the designs are drawn at half the 4 Plus panel's resolution), so sizes stay
// the same on any panel and only layouts that fill the screen grow.
int designToLogical(const GfxRenderer& renderer, int px);
