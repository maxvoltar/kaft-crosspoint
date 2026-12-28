#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "fontIds.h"
#include "StatusScreen.h"
#include "images/ScreenArt.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageHeight = renderer.getScreenHeight();

#if CROSSPOINT_GRAY_UI_4TONE
  // The splash is drawn outside render(), so it asks for smooth edges itself.
  const bool grayFrame = renderer.beginGrayFrame();
#endif
  renderer.clearScreen();
  drawStatusScreen(renderer, {IconLogo, IconLogoW, IconLogoH}, {TitleKaft, TitleKaftW, TitleKaftH}, tr(STR_BOOTING));
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - designToLogical(renderer, 34),
                            "CrossPoint Kaft fork v" CROSSPOINT_VERSION);
  renderer.displayBuffer();
#if CROSSPOINT_GRAY_UI_4TONE
  if (grayFrame) renderer.endGrayFrame();
#endif
}
