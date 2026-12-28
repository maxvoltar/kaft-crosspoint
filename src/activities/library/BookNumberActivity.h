#pragma once

#include <string>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// "Book in series" from Book details: a full screen with the number field and the keypad of Go to %.
// Confirm returns an IntervalResult.
class BookNumberActivity final : public Activity {
 public:
  // `current` is the number as shown now, at the right of the header.
  BookNumberActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string current);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int MAX_NUMBER = 999;

  Rect keypadRect() const;
  Rect fieldRect() const;
  void setNumber(int next);
  void pressKey(int key);
  void close(bool save);

  std::string current;
  int number = -1;  // -1: nothing typed yet
  ButtonNavigator buttonNavigator;
};
