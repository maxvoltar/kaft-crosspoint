#include "UiListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/FocusVisibility.h"
#include "components/MaskIcon.h"
#include "components/UITheme.h"
#if FREEINK_CAP_TOUCH
#include "components/UiAppHelpers.h"
#endif
#include "fontIds.h"

namespace fui = freeink::ui;

UiListActivity::UiListActivity(const char* name, GfxRenderer& renderer, MappedInputManager& mappedInput,
                               const bool wantsTouchLongPress)
    : Activity(name, renderer, mappedInput), UiAppHost(renderer), wantsTouchLongPress(wantsTouchLongPress) {}

void UiListActivity::onEnter() {
  Activity::onEnter();
  activeNav().reset();
  resetUi();
  app.on(ACTION_ROW, &UiListActivity::rowActionTrampoline, this);
#if FREEINK_CAP_TOUCH
  revealedIndex.store(-1);
  app.on(ACTION_SWIPE_DELETE, &UiListActivity::swipeDeleteTrampoline, this);
#endif
  app.setScreen(&UiListActivity::screenTrampoline, this);
  requestUpdate();
}

void UiListActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<UiListActivity*>(user)->buildScreen(screen);
}

void UiListActivity::rowActionTrampoline(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<UiListActivity*>(user);
  if (event.value < 0 || event.value >= self->listCount()) return;
#if FREEINK_CAP_TOUCH
  if (self->revealedIndex.load() >= 0) {
    self->closeSwipeDelete();
    self->app.clearTapFlash();
    return;
  }
#endif
  self->onRowAction(event);
}

#if FREEINK_CAP_TOUCH
void UiListActivity::swipeDeleteTrampoline(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<UiListActivity*>(user);
  if (event.value != self->revealedIndex.load() || !self->canSwipeDelete(event.value)) return;
  self->closeSwipeDelete();
  self->app.clearTapFlash();
  self->swipeDelete(event.value);
}

void UiListActivity::closeSwipeDelete() {
  if (revealedIndex.exchange(-1) >= 0) requestUpdate();
}

void UiListActivity::configureSwipeDelete(UiScreen& screen, fui::ListProps& props) {
  const int row = revealedIndex.load();
  if (row < 0 || row >= listCount() || !canSwipeDelete(row)) return;
  swipeReveal.index = static_cast<int16_t>(row);
  swipeReveal.action = ACTION_SWIPE_DELETE;
  swipeReveal.icon = fui::bitmapFromIcon(icon_trash_2_24);
  swipeReveal.width = static_cast<int16_t>(GUI.hasRowList() ? GUI.rowListRevealWidth(renderer)
                                                            : screen.theme().rowHeight + screen.theme().spaceSm * 2);
  props.reveal = &swipeReveal;
}

bool UiListActivity::handleSwipeDeleteInput() {
  if (!mappedInput.hasTouch()) return false;
  const int openRow = revealedIndex.load();
  if (openRow >= 0) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      closeSwipeDelete();
      return true;
    }
    int x = 0;
    int y = 0;
    if (mappedInput.wasScreenTapped(x, y)) {
      fui::Interaction hit;
      bool onDelete;
      {
        RenderLock lock(*this);
        onDelete = routingReady() && app.hitPublished(x, y, ACTION_SWIPE_DELETE, hit) && hit.value == openRow;
        if (!onDelete && routingReady())
          app.route(fui::InputSnapshot{.touchReleased = true, .touchX = -1, .touchY = -1});
      }
      if (!onDelete) {
        closeSwipeDelete();
        return true;
      }
    }
  }

  int x = 0;
  int y = 0;
  const auto swipe = mappedInput.wasSwipe(&x, &y);
  if (swipe == MappedInputManager::SwipeDir::Right && openRow >= 0) {
    UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
    closeSwipeDelete();
    return true;
  }
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    closeSwipeDelete();
    return false;
  }
  if (swipe != MappedInputManager::SwipeDir::Left) return false;

  fui::Interaction hit;
  {
    RenderLock lock(*this);
    if (!routingReady() || !app.hitPublished(x, y, ACTION_ROW, hit) || !canSwipeDelete(hit.value)) return false;
  }
  UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
  revealedIndex.store(hit.value);
  requestUpdate();
  return true;
}
#endif

void UiListActivity::onRowAction(const fui::ActionEvent& event) {
  activeNav().selected = event.value;
  if (event.longPress) {
    onRowLongPress(event.value);
    return;
  }
  activateIndex(event.value);
}

bool UiListActivity::handleButtons() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onBackButton();
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    const int selected = activeNav().selected;
    if (selected >= 0 && selected < listCount()) activateIndex(selected);
    return true;
  }
  return false;
}

bool UiListActivity::routeListTouch() {
  // Touch goes through the FreeInkApp: render() registered the row hit rects;
  // route the snapshot and let the action trampoline dispatch.
  const auto route = UiAppHost::routeTouch(mappedInput, wantsTouchLongPress);
  // No pressed-state repaint: the render it triggers would drop a slow tap's
  // release inside the uiReady window (tap-to-activate needed two taps), and
  // it costs a second e-ink refresh per tap.
  if (route.routed && app.invalidated()) requestUpdate();
  return static_cast<bool>(route);  // dispatched to the action handler
}

void UiListActivity::moveSelectionTo(const int index) {
#if FREEINK_CAP_TOUCH
  closeSwipeDelete();
#endif
  activeNav().requestSelection(index);
  requestUpdate();
}

void UiListActivity::loop() {
  if (handleCustomInput()) return;
#if FREEINK_CAP_TOUCH
  if (handleSwipeDeleteInput()) return;
#endif
  if (handleButtons()) return;
  if (routeListTouch()) return;

  // Swipes scroll the viewport; the selection stays put (it may scroll
  // off-screen) and button navigation pulls the view back to it.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    auto& n = activeNav();
    const int delta = swipe == MappedInputManager::SwipeDir::Up ? n.inputPageRows() : -n.inputPageRows();
    LOG_DBG("LIST", "%s swipe delta=%d count=%d", name.c_str(), delta, listCount());
    n.requestScroll(delta);
    requestUpdate();
    return;
  }

  navigateButtons();
}

void UiListActivity::navigateButtons() {
  buttonNavigator.onNextPress(
      [this] { moveSelectionTo(ButtonNavigator::nextIndex(activeNav().selected, listCount())); });
  buttonNavigator.onPreviousPress(
      [this] { moveSelectionTo(ButtonNavigator::previousIndex(activeNav().selected, listCount())); });
  // Page by the rows the last build actually drew (pageRows), not the
  // fixed-height visibleRows estimate: with wrapped labels the estimate
  // overshoots and rows between pages would never be shown. The measurement
  // can be one build old while a refresh is in flight; the next layout's
  // feedback corrects the viewport.
  buttonNavigator.onNextContinuous([this] {
    const auto& n = activeNav();
    moveSelectionTo(ButtonNavigator::nextPageIndex(n.selected, listCount(), n.inputPageRows()));
  });
  buttonNavigator.onPreviousContinuous([this] {
    const auto& n = activeNav();
    moveSelectionTo(ButtonNavigator::previousPageIndex(n.selected, listCount(), n.inputPageRows()));
  });
}

void UiListActivity::syncListViewport(UiScreen& screen, fui::ListProps& props, const int selectionOffset) {
  props.toggleCheckbox = true;
  props.toggleWidth = 28;
  props.toggleHeight = 28;
  props.partialTrailingRow = true;
  auto& n = activeNav();
  const int prevTop = n.top;
  const bool trusted = n.trusts(listCount());
  const int drawn = n.drawnRows;

  screen.syncListViewport(n, props, listCount(), selectionOffset);

  // When the selection is already visible in the current viewport (based on
  // the measured drawnRows rather than the unweighted visibleRows estimate),
  // keep selection-follow anchored instead of jumping to top. Explicit swipe
  // scrolling clears followPending and must retain its new viewport.
  if (n.followPending && trusted && drawn > 0) {
    const int sel = props.selectedIndex;
    if (sel >= prevTop && sel < prevTop + drawn) {
      n.top = prevTop;
      props.topIndex = static_cast<uint16_t>(prevTop);
    }
  }
}

void UiListActivity::drawChrome() {
  const char* title = headerTitle();
  if (!title) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight}, title,
                 nullptr, headerBackButton());
}

bool UiListActivity::headerBackButton() const {
  return navTab() == NavTabBar::Tab::None || GUI.tabRootsHaveBack();
}

bool UiListActivity::prepareThemedRows(fui::ListProps& props) {
  if (!GUI.hasRowList()) return false;
  // The theme's row is the minimum height; it grows rows with descriptions.
  props.rowHeight = static_cast<int16_t>(GUI.rowListMinHeight(renderer));
  props.rowGap = 0;
  return true;
}

// Same contract as fui::list for what the activity relies on: virtualized from
// topIndex, one hit rect per fully drawn row (plus the revealed delete cell),
// viewport feedback to props.nav, scroll indicator. A section heading becomes a
// band above its row; a clipped trailing row is opt-in (themedPartialRow).
// No toggles.
void UiListActivity::drawRows(UiScreen& screen, const fui::ListProps& props, const bool themed) {
  if (!themed) {
    screen.list(props);
    return;
  }
  if (props.count == 0 || (!props.items && !props.rowProvider)) return;
  auto& frame = screen.frame();
  const fui::Rect area = screen.body();
  const int revealWidth = GUI.rowListRevealWidth(renderer);
  const int headingHeight = GUI.rowListHeadingHeight(renderer);
  const uint8_t subtitleLines = rowSubtitleLines();
  const uint16_t top = std::min<uint16_t>(props.topIndex, props.count - 1);
  const fui::Rect previousClip = frame.target().clipRect();
  int y = area.y;
  uint16_t drawn = 0;
  bool selectedDrawn = false;
  for (uint16_t i = top; i < props.count; ++i) {
    if (!props.rowProvider &&
        (i < props.itemsWindowFirst ||
         (props.itemsWindowCount > 0 && i - props.itemsWindowFirst >= props.itemsWindowCount)))
      break;
    fui::ListItem scratch;
    if (props.rowProvider) props.rowProvider(props.rowProviderCtx, i, scratch);
    const fui::ListItem& item = props.rowProvider ? scratch : props.items[i - props.itemsWindowFirst];
    const bool hasHeading = item.sectionHeading && item.sectionHeading[0];
    const BaseTheme::ListRowSpec spec{item.label, item.subtitle, item.value, rowIcon(i),
                                      hasHeading ? item.sectionHeading : nullptr, subtitleLines};
    const int height = GUI.rowListHeight(renderer, spec, area.width);
    const bool partial = y + height > area.bottom();
    if (partial && (!themedPartialRow() || area.bottom() - y < props.partialTrailingMinHeight)) break;
    const int rowOffset = hasHeading ? headingHeight : 0;  // the row proper starts below its heading
    if (partial) {
      // Inside any clip already set, as the SDK list does.
      const int cx0 = std::max<int>(area.x, previousClip.x);
      const int cy0 = std::max<int>(y, previousClip.y);
      const int cx1 = std::min<int>(area.x + area.width, previousClip.x + previousClip.width);
      const int cy1 = std::min<int>(area.bottom(), previousClip.y + previousClip.height);
      const fui::Rect clip{static_cast<int16_t>(cx0), static_cast<int16_t>(cy0),
                           static_cast<int16_t>(std::max(0, cx1 - cx0)), static_cast<int16_t>(std::max(0, cy1 - cy0))};
      frame.target().setClipRect(clip);
    } else {
      ++drawn;
    }
    const bool selected = !partial && props.selectedIndex == static_cast<int16_t>(i);
    selectedDrawn = selectedDrawn || selected;

    const fui::Rect full{area.x, static_cast<int16_t>(y), area.width, static_cast<int16_t>(height)};
    const fui::Rect row{area.x, static_cast<int16_t>(y + rowOffset), area.width,
                        static_cast<int16_t>(height - rowOffset)};
    fui::State state = selected ? fui::StateSelected : fui::StateNormal;
    if (props.action != fui::NO_ACTION && item.enabled) {
      // A clipped preview takes taps on its visible part only.
      const fui::Rect hit =
          partial ? fui::Rect{row.x, row.y, row.width, static_cast<int16_t>(area.bottom() - row.y)} : row;
      if (hit.height > 0)
        frame.hit(hit, props.action, item.actionValue, partial ? fui::InputTouch : props.inputMask, state);
    }
    const bool revealed = !partial && props.reveal && props.reveal->index == static_cast<int16_t>(i);
    if (revealed && props.reveal->action != fui::NO_ACTION) {
      const int cellH = row.height - designToLogical(renderer, 1);
      frame.hit(fui::Rect{static_cast<int16_t>(row.right() - revealWidth), row.y, static_cast<int16_t>(revealWidth),
                          static_cast<int16_t>(cellH)},
                props.reveal->action, item.actionValue, fui::InputTouch, fui::StateNormal);
    }
    if (!partial) state = frame.stateFor(props.action, item.actionValue, state);
    // A touch hides the cursor row; a finger's press (focus/active) still shows.
    const bool highlight =
        !partial && (fui::hasState(state, fui::StateFocused) || fui::hasState(state, fui::StateActive) ||
                     (fui::hasState(state, fui::StateSelected) && !focusvis::hidden()));
    GUI.drawRowListRow(renderer, Rect(full.x, full.y, full.width, full.height), spec, highlight,
                       revealed ? revealWidth : 0);
    if (partial) {
      frame.target().setClipRect(previousClip);
      break;
    }
    y += height;
  }
  if (props.scrollIndicator && drawn > 0 && (top > 0 || drawn < props.count)) {
    fui::drawListScrollIndicator(frame.target(), area, props.count, drawn, top,
                                 std::max<int16_t>(props.scrollIndicatorWidth, 0),
                                 props.scrollIndicatorSide == 1 ? 1 : 0, std::max<int16_t>(props.scrollIndicatorInset, 0));
  }
  if (props.nav) {
    props.nav->onListRendered(top, drawn, selectedDrawn);
    if (drawn > 0) props.nav->drawnCount = props.count;
  }
}

void UiListActivity::drawFooter() {
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

int UiListActivity::listBottomInset() const {
  return UITheme::getInstance().getMetrics().buttonHintsHeight + navTabHeight();
}

void UiListActivity::render(RenderLock&&) {
  renderer.clearScreen();
  drawChrome();
  renderUi();
  // Wrapped labels grow rows, so fewer rows can fit than the fixed-height
  // estimate ListNav plans with. list() reports the real layout back
  // (ListNav::onListRendered); when the selection landed past the drawn rows
  // the nav advanced the viewport and asked for another build. Bounded: top
  // strictly advances toward the selection each pass.
  for (int pass = 0; activeNav().consumeRebuildNeeded() && pass < 8; ++pass) {
    renderer.clearScreen();
    drawChrome();
    renderUi();
  }
  drawFooter();
  NavTabBar::draw(renderer, navTab());
  renderer.displayBuffer(cleanNextRefresh ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanNextRefresh = false;
}
