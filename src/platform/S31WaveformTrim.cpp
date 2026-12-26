// ESP32-S31 screen table memory (Metalio Plus). epdiy's my_waveform_trim() keeps a 17 KB static
// scratch table for work done once at start-up. That is internal RAM Wi-Fi needs: with it only
// about 4 KB was left during a join (measured 26/12/2026). The Plus environment replaces the
// function with -Wl,--wrap (platformio.ini), so the linker drops the original and its table.
// This one gives the same result with two passes and no table;
// test/test_waveform_trim.py compares them.
#if FREEINK_DEVICE_METALIO_EINK4_PLUS

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "waveforms/my_waveform_trim.h"

namespace {
constexpr int kMaxPhases = 64;
constexpr int kLevels = 16;

struct Sequence {
  uint8_t steps[kMaxPhases];
  int length = 0;
};

int runLength(const uint8_t* steps, const int start, const int end, const int value) {
  int n = 0;
  while (start + n < end && steps[start + n] == value) n++;
  return n;
}

// One transition's actions: idle ends removed, erase capped, the start of saturation cut.
Sequence trimmed(const EpdWaveformPhases& src, const int to, const int from, const my_waveform_trim_t& trim) {
  const auto* luts = reinterpret_cast<const uint8_t (*)[kLevels][4]>(src.luts);
  uint8_t steps[kMaxPhases];
  for (int f = 0; f < src.phases; f++) steps[f] = (luts[f][to][from / 4] >> (6 - 2 * (from % 4))) & 3;

  int begin = 0;
  while (begin < src.phases && steps[begin] == 0) begin++;
  int end = src.phases;
  while (end > begin && steps[end - 1] == 0) end--;

  Sequence out;
  if (begin >= end) return out;

  const bool toWhite = to == kLevels - 1;
  const uint8_t saturate = toWhite ? 2 : 1;
  const uint8_t erase = toWhite ? 1 : 2;
  const int eraseRun = runLength(steps, begin, end, erase);
  const int saturateRun = runLength(steps, begin + eraseRun, end, saturate);
  const int cut = std::max(0, std::min(toWhite ? trim.white_sat_cut : trim.sat_cut, saturateRun - 1));

  for (int i = std::min(eraseRun, trim.erase_max); i > 0; i--) out.steps[out.length++] = erase;
  for (int i = saturateRun - cut; i > 0; i--) out.steps[out.length++] = saturate;
  for (int i = begin + eraseRun + saturateRun; i < end; i++) out.steps[out.length++] = steps[i];
  return out;
}
}  // namespace

extern "C" int __wrap_my_waveform_trim(const EpdWaveformPhases* src, const my_waveform_trim_t* trim,
                                       uint8_t (*dst)[16][4]) {
  if (!src || !trim || !dst || src->phases <= 0 || src->phases > kMaxPhases) return 0;
  if (trim->erase_max < 0 || trim->sat_cut < 0 || trim->white_sat_cut < 0 || trim->hold < 1) return 0;

  int longest = 0;
  for (int to = 0; to < kLevels; to++) {
    for (int from = 0; from < kLevels; from++) longest = std::max(longest, trimmed(*src, to, from, *trim).length);
  }
  const int phases = longest + trim->hold;
  if (phases > src->phases) return 0;

  // All transitions end together, followed by the hold phases.
  memset(dst, 0, static_cast<size_t>(phases) * kLevels * 4);
  for (int to = 0; to < kLevels; to++) {
    for (int from = 0; from < kLevels; from++) {
      const Sequence sequence = trimmed(*src, to, from, *trim);
      for (int i = 0; i < sequence.length; i++) {
        dst[longest - sequence.length + i][to][from / 4] |= sequence.steps[i] << (6 - 2 * (from % 4));
      }
    }
  }
  return phases;
}

#endif
