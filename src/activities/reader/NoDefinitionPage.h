#pragma once

#include <GfxRenderer.h>
#include <I18n.h>

#include "MappedInputManager.h"
#include "components/StatusMessage.h"
#include "components/UITheme.h"

// Acts on the release: the screens behind this page do too, and would act on it a second time.
inline bool noDefinitionPageClosed(const MappedInputManager& input) {
  return input.wasReleased(MappedInputManager::Button::Back) || input.wasReleased(MappedInputManager::Button::Confirm);
}

// Kaft: the page for a word the dictionary does not have.
inline void drawNoDefinitionPage(GfxRenderer& renderer, const char* word) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight}, word);
  drawMessageScreen(renderer, MessageIcon::List, tr(STR_DICT_NO_DEFINITION), tr(STR_DICT_NO_DEFINITION_BODY), nullptr,
                    true);
  renderer.displayBuffer();
}
