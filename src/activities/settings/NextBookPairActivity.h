#pragma once

#include <string>

#include "activities/Activity.h"
#include "sync/NextBookPairing.h"
#include "util/ButtonNavigator.h"

// "Pair with NextBook": a QR code to scan with the phone, then the number the phone shows.
class NextBookPairActivity final : public Activity {
 public:
  NextBookPairActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("NextBookPair", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  // The phone is in the other hand: nobody touches the reader for a while.
  bool preventAutoSleep() override { return state != State::Connected && state != State::Stopped; }

 private:
  enum class State : uint8_t { Wifi, Starting, Code, Number, Connected, Stopped };
  static constexpr size_t NUMBER_LENGTH = 6;

  State state = State::Wifi;
  NextBookPairing pairing;
  NextBookPairing::Result last = NextBookPairing::Result::Waiting;
  std::string digits;
  int focusedKey = -1;  // for readers with buttons; -1 until one is pressed
  bool closedHere = false;
  ButtonNavigator buttonNavigator;

  void start();
  void handle(NextBookPairing::Result result);
  void setState(State next);
  void pressKey(int key);
  void handleNumberInput();
  void close();
  Rect keypadRect() const;
  Rect fieldRect() const;
  void drawCode() const;
  void drawNumber();
};
