#include "NextBookPairActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <algorithm>

#include "HapticFeedback.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "UiFontIds.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/KaftShade.h"
#include "components/StatusLine.h"
#include "components/StatusMessage.h"
#include "components/UITheme.h"
#include "components/themes/kaft/KaftReaderMenu.h"
#include "fontIds.h"
#include "network/WifiPowerSaveGuard.h"
#include "util/QrUtils.h"

using Result = NextBookPairing::Result;

namespace {
// Keys in the order kaftReaderKeypad draws them: 1-9, delete, 0, Confirm.
constexpr int KEY_COUNT = 12;
constexpr int KEY_DELETE = 9;
constexpr int KEY_ZERO = 10;
constexpr int KEY_CONFIRM = 11;

bool contains(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

void drawCentred(const GfxRenderer& renderer, const Rect& line, const int fontId, const char* text,
                 const EpdFontFamily::Style style, const bool gray) {
  const std::string shown = renderer.truncatedText(fontId, text, line.width, style);
  const int width = renderer.getTextWidth(fontId, shown.c_str(), style);
  const int x = line.x + (line.width - width) / 2;
  const int y = line.y + (line.height - renderer.getLineHeight(fontId)) / 2;
  renderer.drawText(fontId, x, y, shown.c_str(), true, style);
#if CROSSPOINT_GRAY_UI
  if (gray) renderer.tintGray(x, y, width, renderer.getLineHeight(fontId), KaftShade::SECONDARY);
#else
  (void)gray;
#endif
}
}  // namespace

void NextBookPairActivity::onEnter() {
  Activity::onEnter();
  if (WiFi.status() == WL_CONNECTED) {
    start();
    return;
  }
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             close();
                           } else {
                             start();
                           }
                         });
}

void NextBookPairActivity::onExit() {
  Activity::onExit();
  if (WiFi.getMode() == WIFI_MODE_NULL) return;
  WiFi.disconnect(false);
  delay(30);
  if (closedHere) {
    silentRestartToSettingsList();
  } else {
    silentRestart();
  }
}

void NextBookPairActivity::close() {
  closedHere = true;
  finish();
}

void NextBookPairActivity::setState(const State next) {
  {
    RenderLock lock(*this);
    state = next;
    digits.clear();
    focusedKey = -1;
  }
  requestUpdate();
}

void NextBookPairActivity::start() {
  setState(State::Starting);
  requestUpdateAndWait();
  WifiPowerSaveGuard psGuard;
  handle(pairing.start());
}

void NextBookPairActivity::handle(const Result result) {
  {
    RenderLock lock(*this);
    last = result;
  }
  switch (result) {
    case Result::Waiting:
      if (state == State::Number) {
        requestUpdate();                  // asked to slow down: the number stays and can be sent again
      } else if (state != State::Code) {  // the code stays still while the reader asks
        setState(State::Code);
      }
      return;
    case Result::NeedsNumber:
    case Result::WrongNumber:
      setState(State::Number);
      return;
    case Result::Connected:
      setState(State::Connected);
      return;
    case Result::Unreachable:
      // While typing, the number stays and can be sent again.
      if (state == State::Number) {
        requestUpdate();
        return;
      }
      setState(State::Stopped);
      return;
    case Result::Refused:
    case Result::Expired:
      setState(State::Stopped);
      return;
  }
}

// On the screen's foot; the button hints of boards without touch stay clear of it.
Rect NextBookPairActivity::keypadRect() const {
  const Rect content = UITheme::getContentArea(renderer);
  const int height = kaftReaderKeypadHeight(renderer);
  const int bottom = content.y + content.height - UITheme::getInstance().getMetrics().buttonHintsHeight;
  return Rect(content.x, bottom - height, content.width, height);
}

// In the middle of what is left under the header.
Rect NextBookPairActivity::fieldRect() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect keypad = keypadRect();
  const int top = metrics.topPadding + metrics.headerHeight;
  const int height = kaftReaderNumberFieldHeight(renderer);
  return Rect(keypad.x, top + (keypad.y - top - height) / 2, keypad.width, height);
}

void NextBookPairActivity::pressKey(const int key) {
  if (key == KEY_CONFIRM) {
    if (digits.size() < NUMBER_LENGTH) return;
    {
      RenderLock lock(*this);
      statusline::show(renderer, tr(STR_AUTHENTICATING));
    }
    WifiPowerSaveGuard psGuard;
    const Result result = pairing.confirm(digits);
    {
      RenderLock lock(*this);
      statusline::clear();
    }
    handle(result);
    return;
  }
  {
    RenderLock lock(*this);
    if (key == KEY_DELETE) {
      if (digits.empty()) return;
      digits.pop_back();
    } else {
      if (digits.size() >= NUMBER_LENGTH) return;
      digits += static_cast<char>(key == KEY_ZERO ? '0' : '1' + key);
    }
  }
  requestUpdate();
}

void NextBookPairActivity::handleNumberInput() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (focusedKey >= 0) pressKey(focusedKey);
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (!digits.empty() && contains(kaftReaderNumberClearRect(renderer, fieldRect()), x, y)) {
      haptic_feedback::touchAction();
      {
        RenderLock lock(*this);
        digits.clear();
      }
      requestUpdate();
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
  const auto moveFocus = [this](const int step) {
    {
      RenderLock lock(*this);
      focusedKey = focusedKey < 0 ? 0 : (focusedKey + step + KEY_COUNT) % KEY_COUNT;
    }
    requestUpdate();
  };
  buttonNavigator.onNextPress([&moveFocus] { moveFocus(1); });
  buttonNavigator.onPreviousPress([&moveFocus] { moveFocus(-1); });
}

void NextBookPairActivity::loop() {
  switch (state) {
    case State::Wifi:
    case State::Starting:
      return;
    case State::Code:
      if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
        close();
      } else if (pairing.pollDue()) {
        WifiPowerSaveGuard psGuard;
        handle(pairing.poll());
      }
      return;
    case State::Number:
      if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
        close();
      } else {
        handleNumberInput();
      }
      return;
    case State::Connected:
      if (statusConfirmInput(renderer, mappedInput) != StatusConfirm::None) close();
      return;
    case State::Stopped:
      switch (statusConfirmInput(renderer, mappedInput)) {
        case StatusConfirm::Confirm:
          start();
          return;
        case StatusConfirm::Cancel:
          close();
          return;
        case StatusConfirm::None:
          return;
      }
  }
}

// Laid out like the plugin sign-in (Figma 509:40350): a 278 px QR code, 24 px, then three lines, 4 px
// apart, centred as one block.
void NextBookPairActivity::drawCode() const {
  const auto D = [this](const int px) { return designToLogical(renderer, px); };
  const Rect area = statusMessageArea(renderer, false);
  const int textWidth = area.width - 2 * D(16);
  const int textHeight = D(24) + D(20) + D(4) + D(24) + D(4) + D(18);
  const int qr = std::min({D(278), textWidth, area.height - textHeight});
  int y = area.y + std::max(0, (area.height - qr - textHeight) / 2);
  QrUtils::drawQrCode(renderer, Rect{area.x + (area.width - qr) / 2, y, qr, qr}, pairing.link());
  y += qr + D(24);
  const int x = area.x + D(16);
  drawCentred(renderer, Rect{x, y, textWidth, D(20)}, UI_10_FONT_ID, tr(STR_PAIR_SCAN), EpdFontFamily::REGULAR, false);
  y += D(24);
  drawCentred(renderer, Rect{x, y, textWidth, D(24)}, UI_12_FONT_ID, pairing.code().c_str(), EpdFontFamily::BOLD,
              false);
  y += D(28);
  drawCentred(renderer, Rect{x, y, textWidth, D(18)}, UI_SMALL_FONT_ID, tr(STR_PAIR_TYPE_CODE), EpdFontFamily::REGULAR,
              true);
}

void NextBookPairActivity::drawNumber() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect field = fieldRect();
  const char* message = last == Result::WrongNumber   ? tr(STR_PAIR_WRONG_NUMBER)
                        : last == Result::Unreachable ? tr(STR_PAIR_UNREACHABLE)
                                                      : tr(STR_PAIR_TYPE_NUMBER);
  const int line = designToLogical(renderer, 20);
  const int pad = designToLogical(renderer, 16);
  drawCentred(renderer, Rect{field.x + pad, field.y - line, field.width - 2 * pad, line}, UI_10_FONT_ID, message,
              EpdFontFamily::REGULAR, false);
  // In two groups, as on the phone.
  std::string shown = digits;
  if (shown.size() > 3) shown.insert(3, " ");
  kaftReaderNumberField(renderer, field, shown.c_str(), !digits.empty());
  Rect keypad = keypadRect();
  // The panel's color runs on through the bezel clearance at the glass edge.
  if (metrics.buttonHintsHeight == 0) keypad.height = renderer.getScreenHeight() - keypad.y;
  kaftReaderKeypad(renderer, keypad, !digits.empty(), tr(STR_CONFIRM), focusedKey);
}

void NextBookPairActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 tr(STR_PAIR_WITH_NEXTBOOK));
  const char* confirm = "";
  const char* previous = "";
  const char* next = "";
  switch (state) {
    case State::Wifi:
      break;
    case State::Starting:
      drawMessageScreen(renderer, MessageIcon::Sync, tr(STR_CONNECTING), nullptr, nullptr, true);
      break;
    case State::Code:
      drawCode();
      break;
    case State::Number:
      drawNumber();
      confirm = tr(STR_SELECT);
      previous = "-";
      next = "+";
      break;
    case State::Connected: {
      char body[96];
      snprintf(body, sizeof(body), tr(STR_PAIR_SIGNED_IN_AS), KOREADER_STORE.getAccountName().c_str());
      drawMessageScreen(renderer, MessageIcon::Sync, tr(STR_PAIR_CONNECTED),
                        KOREADER_STORE.hasAccount() ? body : tr(STR_PROGRESS_SYNC_READY), tr(STR_DONE), true);
      confirm = tr(STR_DONE);
      break;
    }
    case State::Stopped:
      if (last == Result::Unreachable) {
        drawMessageScreen(renderer, MessageIcon::WifiFailed, tr(STR_PAIR_UNREACHABLE), tr(STR_PAIR_CHECK_WIFI),
                          tr(STR_RETRY), true);
        confirm = tr(STR_RETRY);
      } else {
        const bool expired = last == Result::Expired;
        const char* reason = expired                    ? tr(STR_PAIR_EXPIRED_BODY)
                             : pairing.reason().empty() ? tr(STR_PAIR_DECLINED)
                                                        : pairing.reason().c_str();
        drawMessageScreen(renderer, MessageIcon::Lock, expired ? tr(STR_PAIR_EXPIRED) : tr(STR_PAIR_FAILED), reason,
                          tr(STR_START_OVER), true);
        confirm = tr(STR_START_OVER);
      }
      break;
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirm, previous, next);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
