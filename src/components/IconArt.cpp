#include "IconArt.h"

#include <GfxRenderer.h>
#include <Logging.h>
#include <VectorFontSupport.h>

#if CROSSPOINT_VECTOR_FONTS
#include <FtFont.h>

#include "icons/iconFontData.h"

namespace {
// Icons are drawn by the render task only, like the UI text that shares the FreeType library. The
// bytes stay in flash; the face is made at the first icon and kept (a few KB, in PSRAM).
freeink::font::FtFont* iconFont() {
  static freeink::font::FtFont font;
  static bool failed = false;  // one try: every icon of every frame asks
  if (!font.ready() && !failed) {
    failed = !font.init(ICON_FONT, ICON_FONT_SIZE, 24);
    if (failed) LOG_ERR("ICON", "Icon font: init failed (%d)", font.lastInitError());
  }
  return failed ? nullptr : &font;
}
}  // namespace

void drawIconGlyph(const GfxRenderer& renderer, const uint16_t glyph, int x, int y, const int size, const bool black,
                   const int level) {
  if (glyph == 0 || size <= 0) return;
  freeink::font::FtFont* font = iconFont();
  if (!font) return;
  // One size wherever the icon sits: scaling its two edges apart would round it up or down.
  int zeroX = 0, zeroY = 0, width = size, height = size;
  renderer.physicalRect(zeroX, zeroY, width, height);
  int unusedW = 0, unusedH = 0;
  renderer.physicalRect(x, y, unusedW, unusedH);
  const GfxRenderer::PhysicalScope physical(renderer);
  const auto* bitmap = font->rasterize(glyph, static_cast<uint16_t>(height));
  if (!bitmap) {
    LOG_ERR("ICON", "Icon %04X at %d px: %d", glyph, height, font->lastGlyphError());
    return;
  }
  // The font's em is the artboard: its baseline is the bottom edge.
  renderer.drawCoverage(bitmap->pixels, bitmap->width, bitmap->height, x + bitmap->xoff, y + height + bitmap->yoff,
                        black, level);
}
#else
// Boards without PSRAM have no FreeType and do not run the Kaft theme (UITheme::reload).
void drawIconGlyph(const GfxRenderer&, uint16_t, int, int, int, bool, int) {}
#endif

void drawIconArt(const GfxRenderer& renderer, const IconArt& art, const int x, const int y, const int size,
                 const bool black) {
  drawIconGlyph(renderer, art.gray, x, y, size, black, ICON_GRAY_LEVEL);
  drawIconGlyph(renderer, art.dark, x, y, size, black, ICON_DARK_LEVEL);
  drawIconGlyph(renderer, art.ink, x, y, size, black);
}
