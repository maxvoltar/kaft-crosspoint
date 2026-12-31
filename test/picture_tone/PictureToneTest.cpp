#include <GfxRenderer/PictureTone.h>
#include <gtest/gtest.h>

#include <vector>

namespace {
constexpr int W = 130;
constexpr int H = 195;

// A flat background with letters: strokes of 3 pixels, 9 apart, in the middle.
std::vector<uint8_t> letters(const uint8_t background, const uint8_t ink) {
  std::vector<uint8_t> lum(W * H, background);
  for (int y = 60; y < 120; ++y) {
    for (int x = 20; x < 110; ++x) {
      if (x % 9 < 3) lum[y * W + x] = ink;
    }
  }
  return lum;
}

bool tone(std::vector<uint8_t>& lum, const int width = W, const int height = H) {
  std::vector<uint32_t> scratch(pictureToneScratchBytes(width, height) / sizeof(uint32_t) + 1);
  return toneLightPicture(lum.data(), width, height, reinterpret_cast<uint8_t*>(scratch.data()));
}

int contrast(const std::vector<uint8_t>& lum) { return std::abs(lum[90 * W + 64] - lum[90 * W + 68]); }
}  // namespace

TEST(PictureTone, LeavesDarkPicturesAlone) {
  for (const int background : {0, 32, 90}) {
    auto lum = letters(static_cast<uint8_t>(background), 230);
    const auto before = lum;
    EXPECT_FALSE(tone(lum));
    EXPECT_EQ(lum, before);
  }
}

TEST(PictureTone, SeparatesLettersFromLightBackgrounds) {
  for (const auto& [background, ink] : {std::pair{140, 185}, std::pair{165, 100}, std::pair{220, 170}}) {
    auto lum = letters(static_cast<uint8_t>(background), static_cast<uint8_t>(ink));
    const int before = contrast(lum);
    EXPECT_TRUE(tone(lum));
    EXPECT_GT(contrast(lum), before * 5 / 4) << background;
  }
}

TEST(PictureTone, GrowsWithoutAJump) {
  auto lum = letters(91, 140);
  const auto before = lum;
  EXPECT_TRUE(tone(lum));
  for (size_t i = 0; i < lum.size(); ++i) EXPECT_NEAR(lum[i], before[i], 4);
}

TEST(PictureTone, KeepsPlainPaperPlain) {
  std::vector<uint8_t> lum(W * H, 255);
  tone(lum);
  EXPECT_EQ(lum, std::vector<uint8_t>(W * H, 255));
}

TEST(PictureTone, TakesTinyPictures) {
  for (const auto& [width, height] : {std::pair{1, 1}, std::pair{1, 40}, std::pair{40, 1}, std::pair{2, 3}}) {
    std::vector<uint8_t> lum(static_cast<size_t>(width) * height, 200);
    EXPECT_TRUE(tone(lum, width, height));
  }
  EXPECT_FALSE(toneLightPicture(nullptr, 1, 1, nullptr));
}
