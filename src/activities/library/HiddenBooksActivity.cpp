#include "HiddenBooksActivity.h"

#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>

#include "HiddenBooksStore.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "util/BookThumbs.h"

namespace fui = freeink::ui;
using Cover = BaseTheme::ListRowSpec::Cover;

namespace {
constexpr unsigned long LONG_PRESS_MS = 700;

}  // namespace

HiddenBooksActivity::HiddenBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("HiddenBooks", renderer, mappedInput, /*wantsTouchLongPress=*/true) {}

void HiddenBooksActivity::onEnter() {
  UiListActivity::onEnter();
  rebuildRows();
}

void HiddenBooksActivity::rebuildRows() {
  const auto& books = HIDDEN_BOOKS.getBooks();
  std::vector<std::string> paths(books.rbegin(), books.rend());
  std::vector<BookName> names = lookUpBookNames(paths, /*useIndex=*/GUI.hasRowList());
  RenderLock lock(*this);
  paths_ = std::move(paths);
  names_ = std::move(names);
  thumbs_.assign(paths_.size(), {});
  covers_.assign(paths_.size(), Cover::None);
  coverWork_ = false;
  rowItems_.clear();
  rowItems_.reserve(paths_.size());
  for (size_t i = 0; i < names_.size(); ++i) {
    fui::ListItem item;
    item.label = names_[i].title.c_str();
    if (!names_[i].author.empty()) item.subtitle = names_[i].author.c_str();
    item.icon = listIconFor(UIIcon::FileBook);
    item.actionValue = static_cast<int16_t>(i);
    rowItems_.push_back(item);
  }
  if (nav.selected >= listCount()) nav.selected = listCount() > 0 ? listCount() - 1 : 0;
}

Cover HiddenBooksActivity::rowCover(const int index, const char*& path) const {
  if (covers_[index] == Cover::Art) path = thumbs_[index].c_str();
  return covers_[index];
}

// Looks up the thumbs of the rows from `first` that can be on screen. Missing ones are made in loop().
void HiddenBooksActivity::findCovers(const int first) {
  const int rows = renderer.getScreenHeight() / std::max(1, GUI.rowListMinHeight(renderer)) + 1;
  const int pixels = UITheme::coverThumbPixels(GUI.listCoverThumbHeight(renderer));
  bool pending = false;
  for (int i = first; i < std::min(first + rows, listCount()); ++i) {
    if (covers_[i] == Cover::None) {
      thumbs_[i] = bookthumbs::thumbPath(paths_[i], pixels);
      covers_[i] = thumbs_[i].empty()                   ? Cover::Missing
                   : Storage.exists(thumbs_[i].c_str()) ? Cover::Art
                                                        : Cover::Pending;
    }
    pending = pending || covers_[i] == Cover::Pending;
  }
  coverWork_ = pending;
}

// One missing cover per quiet pass, as in the Library; the list redraws once with all of them.
void HiddenBooksActivity::loop() {
  int x = 0;
  int y = 0;
  if (!coverWork_ || popup_.isActive() || gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasTouchActivity() ||
      mappedInput.isScreenTouchHeld(x, y) || mappedInput.hasRemoteClick() || gpio.rawInputActive()) {
    UiListActivity::loop();
    return;
  }
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  const auto next = std::find(covers_.begin(), covers_.end(), Cover::Pending);
  if (next != covers_.end()) {
    const size_t i = static_cast<size_t>(next - covers_.begin());
    bookthumbs::Result result;
    bookthumbs::makeOrMark(paths_[i], thumbs_[i], UITheme::coverThumbPixels(GUI.listCoverThumbHeight(renderer)),
                           &result);
    covers_[i] = result == bookthumbs::Result::Made ? Cover::Art : Cover::Missing;
    return;
  }
  coverWork_ = false;
  lock.unlock();
  requestUpdate();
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
  if (themed) findCovers(props.topIndex);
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
  popup_.show(names_[index].title.c_str(), options, 1, -1, [this, path](const int choice) {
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
