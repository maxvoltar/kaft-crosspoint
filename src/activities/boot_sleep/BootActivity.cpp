#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "fontIds.h"
#include "StatusScreen.h"
#include "images/ScreenArt.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();
  drawStatusScreen(renderer, {IconLogo, IconLogoW, IconLogoH}, {TitleKaft, TitleKaftW, TitleKaftH}, tr(STR_BOOTING));
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - designToLogical(renderer, 34),
                            "CrossPoint Kaft fork v" CROSSPOINT_VERSION);
  renderer.displayBuffer();
}
