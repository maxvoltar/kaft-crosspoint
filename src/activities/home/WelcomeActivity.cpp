#include "WelcomeActivity.h"

#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "components/HeaderBackTapTarget.h"
#include "components/UITheme.h"

bool WelcomeActivity::due() { return !SETTINGS.welcomeSeen && gpio.hasTouch() && GUI.hasRowList(); }

// Only what works on this reader and is switched on.
WelcomeActivity::WelcomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const bool cleanFirstFrame)
    : Activity("Welcome", renderer, mappedInput), cleanFrame(cleanFirstFrame) {
  const bool light = Frontlight.present();
  const bool warmth = light && Frontlight.hasColorTemperature();
  addRow(StrId::STR_WELCOME_TOP, warmth  ? StrId::STR_WELCOME_TOP_BODY
                                 : light ? StrId::STR_WELCOME_TOP_BODY_NO_WARMTH
                                         : StrId::STR_WELCOME_TOP_BODY_NO_LIGHT);
  addRow(StrId::STR_WELCOME_BOTTOM, StrId::STR_WELCOME_BOTTOM_BODY);
  addRow(StrId::STR_WELCOME_HOLD, StrId::STR_WELCOME_HOLD_BODY);
  if (light && SETTINGS.sideSwipes) {
    if (warmth) {
      addRow(StrId::STR_WELCOME_SIDES, StrId::STR_WELCOME_SIDES_BODY);
    } else {
      addRow(StrId::STR_WELCOME_LEFT, StrId::STR_WELCOME_LEFT_BODY);
    }
  }
  const bool menuTop = SETTINGS.tapTargets == CrossPointSettings::TAP_TARGETS_MENU_TOP;
  addRow(menuTop ? StrId::STR_WELCOME_PAGE_TOP : StrId::STR_WELCOME_MIDDLE, StrId::STR_WELCOME_MENU_BODY);
}

void WelcomeActivity::addRow(const StrId title, const StrId body) { rows[rowCount++] = {title, body}; }

void WelcomeActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void WelcomeActivity::markSeen() {
  SETTINGS.welcomeSeen = 1;
  SETTINGS.saveToFile();
}

void WelcomeActivity::close() {
  markSeen();
  onGoHome();
}

// Another page; the button on the last one closes the screen.
void WelcomeActivity::turn(const int by) {
  const int next = std::clamp(page.load() + by, 0, std::max(0, pageCount.load() - 1));
  if (next == page) return;
  page = next;
  requestUpdate();
}

void WelcomeActivity::loop() {
  using Button = MappedInputManager::Button;
  const int pages = pageCount;
  if (pages == 0) return;
  const bool last = page >= pages - 1;

  int x = 0;
  int y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y) && x >= button.x && x < button.x + button.width &&
                      y >= button.y && y < button.y + button.height;
  if (tapped) haptic_feedback::touchAction();
  if (tapped || mappedInput.wasReleased(Button::Confirm)) {
    if (last) {
      close();
    } else {
      turn(1);
    }
    return;
  }
  if (mappedInput.wasReleased(Button::Back)) {
    if (page > 0) {
      turn(-1);
    } else {
      close();
    }
    return;
  }

  // Trying a swipe here must not close the screen, so it only turns the pages.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left || mappedInput.wasReleased(Button::Down)) {
    turn(1);
  } else if (swipe == MappedInputManager::SwipeDir::Right || mappedInput.wasReleased(Button::Up)) {
    turn(-1);
  }
}

BaseTheme::ListRowSpec WelcomeActivity::rowSpec(const int index, const bool divider) const {
  BaseTheme::ListRowSpec spec;
  spec.title = I18N.get(rows[index].title);
  spec.description = I18N.get(rows[index].body);
  spec.descriptionLines = 4;  // a large Scale, or a longer language
  spec.icon = static_cast<UIIcon>(static_cast<int>(UIIcon::Step1) + index);
  spec.divider = divider;
  return spec;
}

int WelcomeActivity::rowsPerPage(const int width, const int room) const {
  for (int pages = 1; pages < rowCount; ++pages) {
    const int perPage = (rowCount + pages - 1) / pages;
    bool fits = true;
    for (int first = 0; first < rowCount && fits; first += perPage) {
      const int end = std::min(first + perPage, rowCount);
      int height = 0;
      for (int i = first; i < end; ++i) height += GUI.rowListHeight(renderer, rowSpec(i, i < end - 1), width);
      fits = height <= room;
    }
    if (fits) return perPage;
  }
  return 1;
}

void WelcomeActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect content = UITheme::getContentArea(renderer);
  const int width = renderer.getScreenWidth();
  renderer.clearScreen();
  HeaderBackTapTarget::clear();  // no back arrow
  GUI.drawLogoHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_KAFT_WELCOME_TITLE));

  const int top = metrics.topPadding + metrics.headerHeight;
  const int footerH = GUI.segmentedFooterHeight(renderer);
  const int footerY = content.y + content.height - footerH;
  const int perPage = rowsPerPage(content.width, footerY - top);
  const int pages = (rowCount + perPage - 1) / perPage;
  const int shown = std::min<int>(page, pages - 1);
  const int end = std::min((shown + 1) * perPage, rowCount);
  int y = top;
  for (int i = shown * perPage; i < end; ++i) {
    const auto spec = rowSpec(i, i < end - 1);
    const int height = GUI.rowListHeight(renderer, spec, content.width);
    GUI.drawRowListRow(renderer, Rect{content.x, y, content.width, height}, spec, false);
    y += height;
  }

  const char* labels[1] = {shown < pages - 1 ? tr(STR_WELCOME_NEXT) : tr(STR_WELCOME_START)};
  BaseTheme::SegmentedHeaderSpec footer;
  footer.labels = labels;
  footer.count = 1;
  footer.selected = 0;
  BaseTheme::SegmentedHeaderLayout hits;
  GUI.drawSegmentedFooter(renderer, Rect{0, footerY, width, footerH}, footer, hits);
  button = hits.segment[0];
  pageCount = pages;

  renderer.displayBuffer(cleanFrame ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanFrame = false;
}
