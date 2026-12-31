#include "BookChaptersActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include "components/UITheme.h"

namespace fui = freeink::ui;

BookChaptersActivity::BookChaptersActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path)
    : UiListActivity("BookChapters", renderer, mappedInput), path(std::move(path)) {}

void BookChaptersActivity::onEnter() {
  UiListActivity::onEnter();
  // Loaded outside the render lock (it can take a while); only the hand-over is locked.
  auto book = makeUniqueNoThrow<Epub>(path, "/.crosspoint");
  if (book && book->load(true, true)) {
    RenderLock lock(*this);
    epub = std::move(book);
  }
  requestUpdate();
}

const char* BookChaptersActivity::headerTitle() const { return tr(STR_CHAPTERS); }

void BookChaptersActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                  static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), 0});
  if (listCount() == 0) {
    screen.centeredText(tr(STR_NO_CHAPTERS), screen.theme().bodyText);
    return;
  }

  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  props.count = static_cast<uint16_t>(listCount());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  window.refresh(renderer, *epub, nav.top, -1);
  props.items = window.items;
  props.itemsWindowFirst = static_cast<uint16_t>(window.start);
  drawRows(screen, props, themed);
}
