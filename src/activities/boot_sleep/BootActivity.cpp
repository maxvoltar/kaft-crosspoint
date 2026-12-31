#include "BootActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "StatusScreen.h"
#include "components/MaskIcon.h"
#include "components/icons/kaftIcons.h"
#include "fontIds.h"

void BootActivity::onEnter() {
  Activity::onEnter();

  const auto pageHeight = renderer.getScreenHeight();

#if CROSSPOINT_GRAY_UI
  // The splash is drawn outside render(), so it asks for smooth edges itself.
  const bool grayFrame = renderer.beginGrayFrame();
#endif
  renderer.clearScreen();
  drawStatusScreen(renderer, icon_k_logo, icon_title_kaft, tr(STR_BOOTING));
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight - designToLogical(renderer, 34),
                            "CrossPoint Kaft fork v" CROSSPOINT_VERSION);
  renderer.displayBuffer();
#if CROSSPOINT_GRAY_UI
  if (grayFrame) renderer.endGrayFrame();
#endif
}
