#pragma once

#include <cstdint>

#include "KaftShade.h"

class GfxRenderer;

// An icon of the icon font (components/icons/kaftIcons.h): one glyph per tone, 0 where the icon
// lacks it. `ink` is the primary layer, `gray` and `dark` the design's icon/tertiary and icon/secondary.
struct IconArt {
  uint16_t ink;
  uint16_t gray;
  uint16_t dark;
  // Ink bounds of all layers, in 240ths of the artboard's height.
  uint8_t left, right, top, bottom;
};
constexpr int ICON_BOUNDS = 240;

// Panel gray levels of the secondary layers. The same fraction of the way from the icon's colour
// to its plate, so they also work as paper ink on black.
constexpr int ICON_GRAY_LEVEL = KaftShade::ICON_TERTIARY;
constexpr int ICON_DARK_LEVEL = KaftShade::SECONDARY;

// Draws one glyph with its artboard's top left at (x, y) and the artboard `size` high, in the
// caller's units. `black` false is paper ink. `level` >= 0 (0 paper .. 15 ink) draws at that gray,
// as a checker where there are no grays. Nothing is drawn for glyph 0.
void drawIconGlyph(const GfxRenderer& renderer, uint16_t glyph, int x, int y, int size, bool black = true,
                   int level = -1);

// Draws the gray layers, then the ink over them.
void drawIconArt(const GfxRenderer& renderer, const IconArt& art, int x, int y, int size, bool black = true);
