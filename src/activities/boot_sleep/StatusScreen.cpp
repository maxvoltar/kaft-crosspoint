#include "StatusScreen.h"

#include <GfxRenderer.h>

#include "components/MaskIcon.h"
#include "fontIds.h"

void drawStatusScreen(GfxRenderer& renderer, const IconArt& icon, const IconArt& title, const char* subtitle,
                      const int areaHeight) {
  const int pageWidth = renderer.getScreenWidth();
  const int area = areaHeight > 0 ? areaHeight : renderer.getScreenHeight();

  // Design layout: 96 icon, 16 gap, title block 77 (title 278 x 52, subtitle at +60).
  constexpr int kIcon = 96;
  constexpr int kTitleW = 278;
  constexpr int kTitleH = 52;
  constexpr int kGap = 16;
  constexpr int kBlock = 77;
  constexpr int kSubtitleY = 60;
  const int top = (area - designToLogical(renderer, kIcon + kGap + kBlock)) / 2;

  const int iconSize = designToLogical(renderer, kIcon);
  drawIconArt(renderer, icon, (pageWidth - iconSize) / 2, top, iconSize);
  const int titleY = top + designToLogical(renderer, kIcon + kGap);
  drawIconArt(renderer, title, (pageWidth - designToLogical(renderer, kTitleW)) / 2, titleY,
              designToLogical(renderer, kTitleH));
  renderer.drawCenteredText(UI_10_FONT_ID, titleY + designToLogical(renderer, kSubtitleY), subtitle, true,
                            EpdFontFamily::BOLD);
}
