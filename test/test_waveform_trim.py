"""Compare the Metalio Plus my_waveform_trim replacement with epdiy's own."""

from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
EPDIY = ROOT / "freeink-sdk/libs/display/epdiy/src"

# Only what my_waveform_trim uses of epdiy's internal header.
STUB = """
#pragma once
#include <stdint.h>
typedef struct { int phases; const uint8_t* luts; const int* phase_times; } EpdWaveformPhases;
"""

CHECK = r"""
#include <cassert>
#include <cstdlib>
#include <cstring>
#include "waveforms/my_waveform_trim.h"
extern "C" int __wrap_my_waveform_trim(const EpdWaveformPhases*, const my_waveform_trim_t*, uint8_t (*)[16][4]);

int main() {
  static uint8_t luts[64][16][4], a[64][16][4], b[64][16][4];
  srand(1);
  int written = 0;
  for (int round = 0; round < 4000; round++) {
    const int phases = 1 + rand() % 64;
    memset(luts, 0, sizeof(luts));
    for (int to = 0; to < 16; to++) {
      for (int from = 0; from < 16; from++) {
        // Runs of one action, like the real tables, with idle phases at both ends.
        const int last = phases - rand() % (phases / 2 + 1);
        int f = rand() % (phases / 2 + 1);
        while (f < last) {
          const int action = rand() % 4;
          for (int n = 1 + rand() % 12; n > 0 && f < last; n--, f++) {
            luts[f][to][from / 4] |= action << (6 - 2 * (from % 4));
          }
        }
      }
    }
    const EpdWaveformPhases src = {phases, &luts[0][0][0], nullptr};
    const my_waveform_trim_t trim = {rand() % 20 - 1, rand() % 8 - 1, rand() % 8 - 1, rand() % 5};
    memset(a, 0xAA, sizeof(a));
    memset(b, 0xAA, sizeof(b));
    const int n = my_waveform_trim(&src, &trim, a);
    assert(__wrap_my_waveform_trim(&src, &trim, b) == n);
    assert(memcmp(a, b, sizeof(a)) == 0);
    written += n > 0;
  }
  assert(written > 100);
}
"""

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / "waveforms").mkdir()
    # Copies, so that the header finds the stub and not epdiy's real internal header.
    for name in ("my_waveform_trim.c", "my_waveform_trim.h"):
        (work / "waveforms" / name).write_bytes((EPDIY / "waveforms" / name).read_bytes())
    (work / "epd_internals.h").write_text(STUB)
    (work / "check.cpp").write_text(CHECK)
    include = ["-I", str(work), "-Wall", "-Werror"]
    subprocess.run(["cc", "-c", *include, str(work / "waveforms/my_waveform_trim.c"), "-o", str(work / "trim.o")],
                   check=True)
    subprocess.run(["c++", "-std=c++20", "-DFREEINK_DEVICE_METALIO_EINK4_PLUS=1", *include,
                    str(ROOT / "src/platform/S31WaveformTrim.cpp"), str(work / "check.cpp"), str(work / "trim.o"),
                    "-o", str(work / "check")], check=True)
    subprocess.run([str(work / "check")], check=True)
print("waveform trim: same result as epdiy")
