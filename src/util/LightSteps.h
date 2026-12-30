#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>

// The levels the light settings offer, in percent. Brightness has small steps where the light is low and
// larger ones where the eye no longer sees the difference, and 0 is the light off; warmth reads as 0 to 10.
namespace lightsteps {
inline constexpr uint8_t BRIGHTNESS[] = {0, 1, 2, 3, 5, 7, 10, 15, 20, 30, 40, 50, 60, 70, 80, 90, 100};
inline constexpr int BRIGHTNESS_COUNT = static_cast<int>(std::size(BRIGHTNESS));
inline constexpr uint8_t MIN_LIT = BRIGHTNESS[1];  // the dimmest level of a light that is on
inline constexpr int WARMTH_STEP = 10;

inline int nearestBrightness(const int percent) {
  int best = 0;
  for (int i = 1; i < BRIGHTNESS_COUNT; ++i) {
    if (std::abs(BRIGHTNESS[i] - percent) < std::abs(BRIGHTNESS[best] - percent)) best = i;
  }
  return best;
}

// The step above (`up`) or below a level; the level itself may lie between two steps.
inline uint8_t nextBrightness(const int percent, const bool up) {
  if (up) {
    for (const uint8_t step : BRIGHTNESS) {
      if (step > percent) return step;
    }
    return BRIGHTNESS[BRIGHTNESS_COUNT - 1];
  }
  for (int i = BRIGHTNESS_COUNT - 1; i >= 0; --i) {
    if (BRIGHTNESS[i] < percent) return BRIGHTNESS[i];
  }
  return BRIGHTNESS[0];
}

inline uint8_t brightnessAt(const int permille) {
  const int i = (permille * (BRIGHTNESS_COUNT - 1) + 500) / 1000;
  return BRIGHTNESS[i < 0 ? 0 : i >= BRIGHTNESS_COUNT ? BRIGHTNESS_COUNT - 1 : i];
}

inline int brightnessPermille(const int percent) { return nearestBrightness(percent) * 1000 / (BRIGHTNESS_COUNT - 1); }

// Warmth as it is shown: 0 to 10, with a decimal while the auto warmth schedule is between two steps.
inline void warmthText(char* out, const size_t size, const int percent) {
  if (percent % WARMTH_STEP == 0) {
    snprintf(out, size, "%d", percent / WARMTH_STEP);
  } else {
    snprintf(out, size, "%d.%d", percent / WARMTH_STEP, percent % WARMTH_STEP);
  }
}

inline uint8_t nextWarmth(const int percent, const bool up) {
  const int next = up ? (percent / WARMTH_STEP + 1) * WARMTH_STEP : ((percent - 1) / WARMTH_STEP) * WARMTH_STEP;
  return static_cast<uint8_t>(next > 100 ? 100 : percent <= 0 && !up ? 0 : next);
}
}  // namespace lightsteps
