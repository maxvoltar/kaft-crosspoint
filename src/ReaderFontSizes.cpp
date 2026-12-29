#include "ReaderFontSizes.h"

#include <cmath>
#include <cstdlib>
#include <iterator>

#include "BoardFontSizes.h"
#include "components/UITheme.h"

uint8_t snapToNearestPointSize(const uint8_t* sizes, const size_t count, const uint8_t pt) {
  if (!sizes || count == 0) return pt;

  uint8_t best = sizes[0];
  uint8_t bestDelta = best > pt ? best - pt : pt - best;
  for (size_t i = 1; i < count; i++) {
    const uint8_t delta = sizes[i] > pt ? sizes[i] - pt : pt - sizes[i];
    // Strictly-less keeps the smaller size on a tie, since `sizes` is ascending.
    if (delta < bestDelta) {
      best = sizes[i];
      bestDelta = delta;
    }
  }
  return best;
}

namespace {
float realPoints(const uint16_t sizeEighths) {
  return sizeEighths / 8.0f * RASTER_POINTS_DPI / static_cast<float>(BoardConfig::DEFAULT_DEVICE.pixelsPerInch);
}

// Half points matter most in small type: from 9 to 10 the letters grow 11%, from 16 to 17 only 6%.
constexpr int HALF_STEPS_UP_TO = 16 * 2;

int nextLabel(const int halfPoints) { return halfPoints + (halfPoints < HALF_STEPS_UP_TO ? 1 : 2); }

// The size's label in half real points.
int labelHalfPoints(const uint16_t sizeEighths) {
  const float points = realPoints(sizeEighths);
  const int halves = static_cast<int>(lroundf(points * 2.0f));
  return halves <= HALF_STEPS_UP_TO ? halves : static_cast<int>(lroundf(points)) * 2;
}

// The .cpfont sizes the family ships; empty for a TrueType font.
std::vector<uint8_t> bitmapSizes(const SdCardFontRegistry* registry, const char* sdFamilyName) {
  if (registry && sdFamilyName && sdFamilyName[0] != '\0') {
    if (const auto* family = registry->findFamily(sdFamilyName)) {
      if (family->vector) return {};
      auto sizes = family->availableSizes();
      if (!sizes.empty()) return sizes;
    }
  }
#if CROSSPOINT_ALLO_ONLY_UI
  return {};
#else
  return {std::begin(BUILTIN_READER_POINT_SIZES), std::end(BUILTIN_READER_POINT_SIZES)};
#endif
}
}  // namespace

bool readerSizesInRealPoints() {
  return BoardConfig::DEFAULT_DEVICE.pixelsPerInch != 0 && UITheme::getInstance().isKaft();
}

std::string readerSizeLabel(const uint16_t sizeEighths) {
  if (!readerSizesInRealPoints()) return std::to_string((sizeEighths + 4) / 8);
  const int halves = labelHalfPoints(sizeEighths);
  std::string label = std::to_string(halves / 2);
  if (halves % 2) label += ".5";
  return label;
}

std::vector<uint16_t> readerSizeSteps(const SdCardFontRegistry* registry, const char* sdFamilyName) {
  std::vector<uint16_t> steps;
  const std::vector<uint8_t> shipped = bitmapSizes(registry, sdFamilyName);
  if (!shipped.empty()) {
    for (const uint8_t pt : shipped) {
      const uint16_t size = pt * 8;
      // Two sizes with one label would look like a dead step.
      if (steps.empty() || readerSizeLabel(steps.back()) != readerSizeLabel(size)) steps.push_back(size);
    }
    return steps;
  }

  constexpr uint16_t minSize = MIN_VECTOR_READER_POINT_SIZE * 8;
  constexpr uint16_t maxSize = MAX_VECTOR_READER_POINT_SIZE * 8;
  if (!readerSizesInRealPoints()) {
    for (uint16_t size = minSize; size <= maxSize; size += 8) steps.push_back(size);
    return steps;
  }
  const float eighthsPerHalfPoint = BoardConfig::DEFAULT_DEVICE.pixelsPerInch / RASTER_POINTS_DPI * 4.0f;
  const int last = labelHalfPoints(maxSize);
  for (int halves = labelHalfPoints(minSize); halves <= last; halves = nextLabel(halves)) {
    steps.push_back(vectorReaderSizeEighths(static_cast<uint16_t>(lroundf(halves * eighthsPerHalfPoint))));
  }
  return steps;
}

int readerSizeStepIndex(const std::vector<uint16_t>& steps, const uint16_t sizeEighths) {
  const std::string label = readerSizeLabel(sizeEighths);
  int nearest = 0;
  for (size_t i = 0; i < steps.size(); ++i) {
    if (readerSizeLabel(steps[i]) == label) return static_cast<int>(i);
    if (std::abs(steps[i] - sizeEighths) < std::abs(steps[nearest] - sizeEighths)) nearest = static_cast<int>(i);
  }
  return nearest;
}
