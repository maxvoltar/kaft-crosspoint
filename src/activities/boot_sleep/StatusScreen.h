#pragma once

#include "components/IconArt.h"

class GfxRenderer;

// Centred icon, title and one subtitle line, as in the boot, sleep and crash
// designs. `title` is one of the icon_title_* drawings. `areaHeight` is the
// logical height the block is centred in (0 = the whole screen). Draws black
// ink; the caller clears the screen first. Edges are soft only in a gray frame
// (GfxRenderer::beginGrayFrame).
void drawStatusScreen(GfxRenderer& renderer, const IconArt& icon, const IconArt& title, const char* subtitle,
                      int areaHeight = 0);
