#pragma once

#include <I18n.h>

#include <atomic>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"

// "Welcome to Kaft" (Figma 752:41197): the swipes, holds and taps that nothing on a screen shows.
// Comes before the Library once, on new readers and after the update that brought it. The button, Back on
// the first page, Home and the swipe up from the bottom close it for good; falling asleep does not.
class WelcomeActivity final : public Activity {
 public:
  WelcomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool cleanFirstFrame);

  // Not closed before, on a touchscreen reader with the Kaft theme.
  static bool due();
  static void markSeen();

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int MAX_ROWS = 5;
  struct Row {
    StrId title;
    StrId body;
  };
  Row rows[MAX_ROWS]{};
  int rowCount = 0;
  bool cleanFrame;

  // At a large Scale the rows take more than one page. The render task counts the pages (0: not drawn yet).
  std::atomic<int> page{0};
  std::atomic<int> pageCount{0};
  Rect button;  // written by the render task before pageCount

  void addRow(StrId title, StrId body);
  BaseTheme::ListRowSpec rowSpec(int index, bool divider) const;
  // Rows per page: evenly over the fewest pages of `room` height.
  int rowsPerPage(int width, int room) const;
  void turn(int by);
  void close();
};
