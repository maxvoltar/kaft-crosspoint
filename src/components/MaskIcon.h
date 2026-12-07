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

// A multi-tone icon: `ink` is the primary layer, `gray` and `dark` the design's
// secondary grays (#92908d, #5c5b59). Any may be null; all are bit 0 = ink masks.
struct MaskArt {
  const uint8_t* ink;
  const uint8_t* gray;
  const uint8_t* dark = nullptr;
};

// Panel gray levels of the secondary layers: #92908d and #5c5b59. The same
// fraction of the way from the icon's colour to its plate, so they also work as
// paper ink on black.
constexpr int MASK_SECONDARY_LEVEL = 6;
constexpr int MASK_DARK_LEVEL = 10;

// Draws the gray layers, then the ink over them. `black` false is paper ink (on a
// dark plate).
void drawMaskArt(const GfxRenderer& renderer, const MaskArt& art, int srcSize, int x, int y, int size,
                 bool black = true);

// Physical panel pixels to logical units (rounded).
int physicalToLogical(const GfxRenderer& renderer, int px);
// Kaft design pixels to logical units. One design pixel is two physical pixels
// (the designs are drawn at half the 4 Plus panel's resolution), so sizes stay
// the same on any panel and only layouts that fill the screen grow.
int designToLogical(const GfxRenderer& renderer, int px);
