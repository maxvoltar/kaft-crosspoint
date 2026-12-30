#include <gtest/gtest.h>

#include "util/LightSteps.h"
#include "util/SideSwipe.h"

namespace {
constexpr int W = 600;
constexpr int H = 1000;
// 11 levels: 60 px of travel each.
int levels(SideSwipe::Side) { return 11; }
int drag(SideSwipe& s, const int x0, const int y0, const int x1, const int y1) {
  int total = s.move(x0, y0, W, H, levels);
  for (int i = 1; i <= 50; ++i) total += s.move(x0 + (x1 - x0) * i / 50, y0 + (y1 - y0) * i / 50, W, H, levels);
  return total;
}
}  // namespace

TEST(SideSwipe, FollowsTheFingerOnBothSides) {
  SideSwipe s;
  EXPECT_EQ(drag(s, 50, 700, 50, 390), 5);
  EXPECT_EQ(s.activeSide(), SideSwipe::Side::Left);
  s.reset();
  EXPECT_EQ(drag(s, 550, 300, 550, 610), -5);
  EXPECT_EQ(s.activeSide(), SideSwipe::Side::Right);
}

TEST(SideSwipe, TwoSamplesAreEnoughForAFlick) {
  SideSwipe s;
  EXPECT_EQ(s.move(50, 700, W, H, levels), 0);
  EXPECT_EQ(s.move(50, 390, W, H, levels), 5);
}

TEST(SideSwipe, ComingBackWorksRightAway) {
  SideSwipe s;
  drag(s, 50, 800, 50, 200);
  EXPECT_EQ(s.move(50, 265, W, H, levels), -1);
}

TEST(SideSwipe, LeavesOtherTouchesAlone) {
  const int touches[][4] = {
      {300, 700, 300, 300},  // the middle
      {50, 500, 400, 480},   // a page turn
      {50, 100, 50, 600},    // from the top edge: control panel
      {50, 900, 50, 400},    // from the bottom edge: home
      {50, 500, 55, 559},    // a tap that rolled
  };
  for (const auto& t : touches) {
    SideSwipe s;
    EXPECT_EQ(drag(s, t[0], t[1], t[2], t[3]), 0);
    EXPECT_FALSE(s.active());
  }
  // A page turn in a curve, starting more down than sideways.
  SideSwipe curve;
  curve.move(550, 500, W, H, levels);
  EXPECT_EQ(curve.move(512, 565, W, H, levels), 0);
  EXPECT_EQ(curve.move(250, 590, W, H, levels), 0);
  EXPECT_FALSE(curve.active());

  // A page turn that bends upwards stays a page turn.
  SideSwipe s;
  drag(s, 50, 500, 200, 500);
  EXPECT_EQ(s.move(200, 200, W, H, levels), 0);
}

TEST(SideSwipe, ASideWithoutLevelsDoesNothing) {
  SideSwipe s;
  const auto none = [](SideSwipe::Side) { return 0; };
  s.move(550, 700, W, H, none);
  EXPECT_EQ(s.move(550, 300, W, H, none), 0);
  EXPECT_FALSE(s.active());
}

TEST(LightSteps, OneSwipeCoversTheWholeRange) {
  uint8_t level = 0;
  for (int i = 1; i < lightsteps::BRIGHTNESS_COUNT; ++i) level = lightsteps::nextBrightness(level, true);
  EXPECT_EQ(level, 100);
  for (int i = 1; i < lightsteps::BRIGHTNESS_COUNT; ++i) level = lightsteps::nextBrightness(level, false);
  EXPECT_EQ(level, 0);
  EXPECT_EQ(lightsteps::nextBrightness(0, false), 0);
  EXPECT_EQ(lightsteps::brightnessAt(0), 0);
}
