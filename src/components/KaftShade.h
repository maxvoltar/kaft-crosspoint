#pragma once

#include <HalDisplay.h>

// Kaft's gray tokens as panel levels (0 paper .. 15 ink), named after Figma's
// UI colour tokens. A 16-gray panel (Metalio E-Ink4-Plus) gets the design's
// finer grays; a four-tone panel (X4 Pro) gets Figma's "4 shades" (0, 5, 10,
// 15). Chosen at compile time, so each build carries only its own values.
namespace KaftShade {
#if CROSSPOINT_GRAY_UI_4TONE
constexpr int PAPER = 0;         // surface/default
constexpr int PLACEHOLDER = 5;   // surface/placeholder
constexpr int DIVIDER = 5;       // border/subtle
constexpr int TRACK = 5;         // fill/track
constexpr int TERTIARY = 5;      // text/tertiary, icon/tertiary
constexpr int SECONDARY = 10;    // text/secondary, icon/secondary
constexpr int STRONG = 15;       // fill/strong
constexpr int INK = 15;          // text/primary
// Veil over the screen behind a sheet, permille. The design's 30% would take
// light gray to dark, which one-pass frames show as black, hiding labels on it.
constexpr int SHEET_VEIL = 200;
#else
constexpr int PAPER = 0;         // surface/default
constexpr int PLACEHOLDER = 1;   // surface/placeholder, #d0cec9
constexpr int DIVIDER = 3;       // border/subtle, #b8b6b2
constexpr int TRACK = 4;         // fill/track, #c4c2be
constexpr int TERTIARY = 6;      // text/tertiary, icon/tertiary, #92908d
constexpr int SECONDARY = 10;    // text/secondary, icon/secondary, #5c5b59
constexpr int STRONG = 13;       // fill/strong: level 10 reads too light on the glass
constexpr int INK = 15;          // text/primary
constexpr int SHEET_VEIL = 300;  // permille, over the screen behind a sheet
#endif
}  // namespace KaftShade
