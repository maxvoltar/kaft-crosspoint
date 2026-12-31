#include "PictureTone.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
// Tune here. Median luminance up to which a picture is left alone, and from which it gets everything.
constexpr int DARK_MEDIAN = 90;
constexpr int LIGHT_MEDIAN = 135;
// Tones are spread around the median until 2% to 98% of the pixels span this much, at most MAX_GAIN times.
constexpr float FULL_SPAN = 190.0f;
constexpr float MAX_GAIN = 1.8f;
// A lighter median than this is brought back toward it, by a gamma of at most MAX_GAMMA.
constexpr float PAPER_MEDIAN = 0.66f;
constexpr float MAX_GAMMA = 1.4f;
// How much edges stand out: from the area around them (percent, and at most this many levels), and from the
// pixels right beside them (percent).
constexpr int AREA_PERCENT = 60;
constexpr int AREA_LIMIT = 70;
constexpr int EDGE_PERCENT = 50;

int percentile(const uint32_t* histogram, const uint32_t pixels, const int percent) {
  const uint32_t target = static_cast<uint32_t>(static_cast<uint64_t>(pixels) * percent / 100);
  uint32_t seen = 0;
  for (int lum = 0; lum < 255; ++lum) {
    seen += histogram[lum];
    if (seen > target) return lum;
  }
  return 255;
}

// The new luminance of each old one, `strength` (0 to 1) of the way.
void buildCurve(uint8_t* curve, const int low, const int median, const int high, const float strength) {
  const float gain = std::clamp(FULL_SPAN / static_cast<float>(std::max(1, high - low)), 1.0f, MAX_GAIN);
  const float middle = static_cast<float>(median) / 255.0f;
  const float gamma =
      middle > PAPER_MEDIAN && middle < 1.0f ? std::min(logf(PAPER_MEDIAN) / logf(middle), MAX_GAMMA) : 1.0f;
  for (int lum = 0; lum < 256; ++lum) {
    const float spread = std::clamp((median + (lum - median) * gain) / 255.0f, 0.0f, 1.0f);
    const float toned = 255.0f * powf(spread, gamma);
    curve[lum] = static_cast<uint8_t>(lroundf(lum + (toned - lum) * strength));
  }
}

// Mean of a square around each pixel of one row, from the sums of its columns.
class RowMean {
 public:
  RowMean(const uint8_t* picture, uint32_t* sums, int width, int height, int radius)
      : picture(picture), sums(sums), width(width), height(height), radius(radius) {
    memset(sums, 0, width * sizeof(*sums));
    for (int y = 0; y < std::min(radius, height); ++y) add(y);
  }
  // Rows in order, from 0.
  void startRow(const int y) {
    if (y + radius < height) add(y + radius);
    if (y - radius - 1 >= 0) remove(y - radius - 1);
    rows = std::min(y + radius, height - 1) - std::max(y - radius, 0) + 1;
    total = 0;
    for (int x = 0; x < std::min(radius, width); ++x) total += sums[x];
  }
  // Pixels in order, from 0.
  int at(const int x) {
    if (x + radius < width) total += sums[x + radius];
    if (x - radius - 1 >= 0) total -= sums[x - radius - 1];
    const int columns = std::min(x + radius, width - 1) - std::max(x - radius, 0) + 1;
    return static_cast<int>(total / static_cast<uint32_t>(rows * columns));
  }

 private:
  void add(const int y) {
    const uint8_t* row = picture + static_cast<size_t>(y) * width;
    for (int x = 0; x < width; ++x) sums[x] += row[x];
  }
  void remove(const int y) {
    const uint8_t* row = picture + static_cast<size_t>(y) * width;
    for (int x = 0; x < width; ++x) sums[x] -= row[x];
  }

  const uint8_t* picture;
  uint32_t* sums;
  int width, height, radius;
  int rows = 1;
  uint32_t total = 0;
};
}  // namespace

// Two rows of column sums (the first also holds the histogram), the curve, and a copy of the picture.
size_t pictureToneScratchBytes(const int width, const int height) {
  return std::max(static_cast<size_t>(width) * 2, size_t{256}) * sizeof(uint32_t) + 256 +
         static_cast<size_t>(width) * height;
}

bool toneLightPicture(uint8_t* lum, const int width, const int height, uint8_t* scratch) {
  if (!lum || !scratch || width <= 0 || height <= 0) return false;
  const size_t pixels = static_cast<size_t>(width) * height;
  auto* const words = reinterpret_cast<uint32_t*>(scratch);
  uint8_t* const curve = scratch + std::max(static_cast<size_t>(width) * 2, size_t{256}) * sizeof(uint32_t);
  uint8_t* const copy = curve + 256;

  memset(words, 0, 256 * sizeof(uint32_t));
  for (size_t i = 0; i < pixels; ++i) ++words[lum[i]];
  const int median = percentile(words, pixels, 50);
  if (median <= DARK_MEDIAN) return false;
  const float strength =
      std::min(1.0f, static_cast<float>(median - DARK_MEDIAN) / static_cast<float>(LIGHT_MEDIAN - DARK_MEDIAN));
  buildCurve(curve, percentile(words, pixels, 2), median, percentile(words, pixels, 98), strength);

  for (size_t i = 0; i < pixels; ++i) copy[i] = curve[lum[i]];
  const int areaPercent = static_cast<int>(AREA_PERCENT * strength);
  const int edgePercent = static_cast<int>(EDGE_PERCENT * strength);
  RowMean area(copy, words, width, height, std::max(3, width / 16));
  RowMean beside(copy, words + width, width, height, 1);
  for (int y = 0; y < height; ++y) {
    area.startRow(y);
    beside.startRow(y);
    const size_t row = static_cast<size_t>(y) * width;
    for (int x = 0; x < width; ++x) {
      const int value = copy[row + x];
      const int fromArea = std::clamp(value - area.at(x), -AREA_LIMIT, AREA_LIMIT);
      const int fromBeside = value - beside.at(x);
      lum[row + x] =
          static_cast<uint8_t>(std::clamp(value + (fromArea * areaPercent + fromBeside * edgePercent) / 100, 0, 255));
    }
  }
  return true;
}
