#include "BookNumberActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "components/themes/kaft/KaftReaderMenu.h"

namespace {
// Keys in the order kaftReaderKeypad draws them: 1-9, delete, 0, Confirm.
constexpr int KEY_COUNT = 12;
constexpr int KEY_DELETE = 9;
constexpr int KEY_ZERO = 10;
constexpr int KEY_CONFIRM = 11;

bool contains(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}
}  // namespace

BookNumberActivity::BookNumberActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string current)
    : Activity("BookNumber", renderer, mappedInput), current(std::move(current)) {}

void BookNumberActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

// On the screen's foot; the button hints of boards without touch stay clear of it.
Rect BookNumberActivity::keypadRect() const {
  const Rect content = UITheme::getContentArea(renderer);
  const int height = kaftReaderKeypadHeight(renderer);
  const int bottom = content.y + content.height - UITheme::getInstance().getMetrics().buttonHintsHeight;
  return Rect(content.x, bottom - height, content.width, height);
}

// In the middle of what is left under the header.
Rect BookNumberActivity::fieldRect() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect keypad = keypadRect();
  const int top = metrics.topPadding + metrics.headerHeight;
  const int height = kaftReaderNumberFieldHeight(renderer);
  return Rect(keypad.x, top + (keypad.y - top - height) / 2, keypad.width, height);
}

void BookNumberActivity::setNumber(const int next) {
  if (next == number || next > MAX_NUMBER) return;
  {
    RenderLock lock(*this);
    number = next;
  }
  requestUpdate();
}

void BookNumberActivity::pressKey(const int key) {
  if (key == KEY_CONFIRM) {
    if (number >= 0) close(true);
  } else if (key == KEY_DELETE) {
    setNumber(number >= 10 ? number / 10 : -1);
  } else {
    const int digit = key == KEY_ZERO ? 0 : key + 1;
    setNumber(number <= 0 ? digit : number * 10 + digit);
  }
}

void BookNumberActivity::close(const bool save) {
  ActivityResult result;
  if (save) result = IntervalResult{static_cast<uint32_t>(number)};
  result.isCancelled = !save;
  setResult(std::move(result));
  finish();
}

void BookNumberActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back)) {
    close(false);
    return;
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (number >= 0) close(true);
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (number >= 0 && contains(kaftReaderNumberClearRect(renderer, fieldRect()), x, y)) {
      haptic_feedback::touchAction();
      setNumber(-1);
      return;
    }
    const Rect keypad = keypadRect();
    for (int key = 0; key < KEY_COUNT; ++key) {
      if (!contains(kaftReaderKeypadKeyRect(renderer, keypad, key), x, y)) continue;
      haptic_feedback::touchAction();
      pressKey(key);
      return;
    }
    return;
  }
  // The buttons step from the number the book has now.
  const int from = number >= 0 ? number : atoi(current.c_str());
  buttonNavigator.onNextPress([this, from] { setNumber(from + 1); });
  buttonNavigator.onPreviousPress([this, from] { setNumber(std::max(0, from - 1)); });
}

void BookNumberActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawValueHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                      tr(STR_BOOK_IN_SERIES), current.c_str());
  const std::string digits = number >= 0 ? std::to_string(number) : std::string();
  kaftReaderNumberField(renderer, fieldRect(), digits.c_str(), number >= 0);
  Rect keypad = keypadRect();
  // The panel's color runs on through the bezel clearance at the glass edge.
  if (metrics.buttonHintsHeight == 0) keypad.height = renderer.getScreenHeight() - keypad.y;
  kaftReaderKeypad(renderer, keypad, number >= 0, tr(STR_CONFIRM), -1);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_CONFIRM), "-", "+");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
