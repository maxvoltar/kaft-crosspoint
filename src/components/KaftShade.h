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
constexpr int DIVIDER = 10;      // border/subtle: the light gray is too faint for a thin line
constexpr int TRACK = 5;         // fill/track
constexpr int TERTIARY = 5;      // text/tertiary
constexpr int ICON_TERTIARY = 10;  // icon/tertiary: the light gray is too faint for a small icon
constexpr int SECONDARY = 10;    // text/secondary, icon/secondary
constexpr int STRONG = 15;       // fill/strong
constexpr int INK = 15;          // text/primary
#else
constexpr int PAPER = 0;         // surface/default
constexpr int PLACEHOLDER = 1;   // surface/placeholder, #d0cec9
constexpr int DIVIDER = 3;       // border/subtle, #b8b6b2
constexpr int TRACK = 4;         // fill/track, #c4c2be
constexpr int TERTIARY = 6;      // text/tertiary, #92908d
constexpr int ICON_TERTIARY = TERTIARY;  // icon/tertiary
constexpr int SECONDARY = 10;    // text/secondary, icon/secondary, #5c5b59
constexpr int STRONG = 13;       // fill/strong: level 10 reads too light on the glass
constexpr int INK = 15;          // text/primary
#endif

// The levels that cannot simply be complemented at night. Still drawing levels:
// the display turns them over with the rest of the frame.
#if CROSSPOINT_GRAY_UI_4TONE
inline int placeholder() { return PLACEHOLDER; }
// Dark gray on black, as in the day it is dark gray on white.
inline int divider() { return display.isInverted() ? 5 : DIVIDER; }
#else
// The panel's darkest grays are all but black, so a plate next to black paper needs a larger step.
inline int placeholder() { return display.isInverted() ? 4 : PLACEHOLDER; }
inline int divider() { return DIVIDER; }
#endif
}  // namespace KaftShade
