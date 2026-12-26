#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "lib/GfxRenderer/MirrorEdges.h"

namespace {
// Draws `picture` at (x, y) on a screen of dots and returns the mirrored result.
std::vector<std::string> mirrored(const std::vector<std::string>& picture, int x, int y, int screenW, int screenH) {
  std::vector<std::string> screen(screenH, std::string(screenW, '.'));
  const int w = static_cast<int>(picture[0].size());
  const int h = static_cast<int>(picture.size());
  for (int row = 0; row < h; ++row) {
    for (int col = 0; col < w; ++col) {
      if (x + col >= 0 && x + col < screenW && y + row >= 0 && y + row < screenH)
        screen[y + row][x + col] = picture[row][col];
    }
  }
  forEachMirroredPixel(x, y, w, h, screenW, screenH,
                       [&](int toX, int toY, int fromX, int fromY) { screen[toY][toX] = screen[fromY][fromX]; });
  return screen;
}
using Rows = std::vector<std::string>;
}  // namespace

TEST(MirrorEdges, FillsAboveAndBelow) {
  EXPECT_EQ(mirrored({"abc", "def"}, 0, 1, 3, 4), (Rows{"abc", "abc", "def", "def"}));
}

TEST(MirrorEdges, FillsTheSides) { EXPECT_EQ(mirrored({"abc", "def"}, 2, 0, 7, 2), (Rows{"baabccb", "eddeffe"})); }

TEST(MirrorEdges, FillsCornersAndRepeatsWhenTheGapIsBiggerThanThePicture) {
  EXPECT_EQ(mirrored({"ab"}, 1, 1, 7, 3), (Rows{"aabbaab", "aabbaab", "aabbaab"}));
  EXPECT_EQ(mirrored({"a", "b"}, 0, 5, 1, 7), (Rows{"a", "a", "b", "b", "a", "a", "b"}));
}

TEST(MirrorEdges, LeavesAFullScreenPictureAlone) {
  EXPECT_EQ(mirrored({"ab", "cd"}, 0, 0, 2, 2), (Rows{"ab", "cd"}));
  EXPECT_EQ(mirrored({"abcd"}, -1, 0, 2, 1), (Rows{"bc"}));
}
