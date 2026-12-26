#include "HiddenBooksActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "HiddenBooksStore.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"

namespace fui = freeink::ui;

namespace {
constexpr unsigned long LONG_PRESS_MS = 700;

std::string displayName(const std::string& path) {
  const size_t slash = path.rfind('/');
  std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  const size_t dot = name.rfind('.');
  if (dot != std::string::npos && dot > 0) name.resize(dot);
  return name;
}
}  // namespace

HiddenBooksActivity::HiddenBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("HiddenBooks", renderer, mappedInput, /*wantsTouchLongPress=*/true) {}

void HiddenBooksActivity::onEnter() {
  UiListActivity::onEnter();
  rebuildRows();
}

void HiddenBooksActivity::rebuildRows() {
  const auto& books = HIDDEN_BOOKS.getBooks();
  paths_.assign(books.rbegin(), books.rend());
  titles_.clear();
  titles_.reserve(paths_.size());
  for (const auto& path : paths_) titles_.push_back(displayName(path));
  rowItems_.clear();
  rowItems_.reserve(paths_.size());
  for (size_t i = 0; i < titles_.size(); ++i) {
    fui::ListItem item;
    item.label = titles_[i].c_str();
    item.icon = listIconFor(UIIcon::FileBook);
    item.actionValue = static_cast<int16_t>(i);
    rowItems_.push_back(item);
  }
  if (nav.selected >= listCount()) nav.selected = listCount() > 0 ? listCount() - 1 : 0;
}

const char* HiddenBooksActivity::headerTitle() const { return tr(STR_HIDDEN_BOOKS); }

void HiddenBooksActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - (safe.x + safe.width)),
      static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), static_cast<int16_t>(safe.x)});
  if (rowItems_.empty()) return;  // drawChrome draws the empty state

  fui::ListProps props;
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowItems_.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch | fui::InputLongPress;
  const bool themed = prepareThemedRows(props);
  syncListViewport(screen, props);
  drawRows(screen, props, themed);
}

void HiddenBooksActivity::drawChrome() {
  UiListActivity::drawChrome();
  if (!rowItems_.empty()) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect content = UITheme::getContentArea(renderer);
  const int top = metrics.topPadding + metrics.headerHeight;
  const int bottom = content.y + content.height - metrics.buttonHintsHeight;
  GUI.drawEmptyState(renderer, Rect{content.x, top, content.width, bottom - top}, BaseTheme::EmptyIcon::Book,
                     tr(STR_NO_HIDDEN_BOOKS), tr(STR_HIDDEN_BOOKS_EMPTY_BODY));
}

void HiddenBooksActivity::activateIndex(const int index) {
  if (index < 0 || index >= listCount()) return;
  app.clearTapFlash();
  activityManager.goToReader(paths_[index]);
}

void HiddenBooksActivity::onRowLongPress(const int index) {
  if (popup_.isActive() || index < 0 || index >= listCount()) return;
  app.clearTapFlash();
  nav.selected = index;
  showActions(index);
}

void HiddenBooksActivity::showActions(const int index) {
  const char* options[] = {tr(STR_SHOW_IN_LIBRARY)};
  const std::string path = paths_[index];
  popup_.show(titles_[index].c_str(), options, 1, 0, [this, path](const int choice) {
    if (choice != 0) return;
    HIDDEN_BOOKS.show(path);
    rebuildRows();
    requestUpdate(true);
  });
  requestUpdate();
}

bool HiddenBooksActivity::handleCustomInput() {
  return popup_.handleInput(mappedInput, [this] { requestUpdate(); });
}

bool HiddenBooksActivity::handleButtons() {
  if (listCount() > 0 && mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, LONG_PRESS_MS)) {
    showActions(nav.selected);
    return true;
  }
  return UiListActivity::handleButtons();
}

void HiddenBooksActivity::render(RenderLock&& lock) {
  if (popup_.processRender(renderer, mappedInput)) return;
  UiListActivity::render(std::move(lock));
}
