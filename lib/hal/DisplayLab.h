#pragma once

#include <HalDisplay.h>

// The display lab: a screen in test builds to change how frames are drawn while
// the reader runs, and to see what each redraw did (docs/eink-refresh.md). Only
// the *_lab environments turn it on; other builds carry none of it.
#ifndef CROSSPOINT_DISPLAY_LAB
#define CROSSPOINT_DISPLAY_LAB 0
#endif
#if !CROSSPOINT_GRAY_UI
#undef CROSSPOINT_DISPLAY_LAB
#define CROSSPOINT_DISPLAY_LAB 0
#endif

#if CROSSPOINT_DISPLAY_LAB
#include <cstddef>
#include <cstdint>

namespace displaylab {

enum class Knob : uint8_t {
#if CROSSPOINT_GRAY_UI_4TONE
  CalmRedraws,  // Held passes instead of the older path that blinks every gray
  ScrollFlash,  // a flash on each scroll step
  FlashAbove,   // percent of the screen
  CleanAfter,   // percent added up, 0 = never
  LightLift,    // frames
  DarkLift,     // frames
#else
  QuickKeys,     // key presses leave their slow edge pixels for later
  OverlapKeys,   // a key press joins the one being drawn
  QuickScreens,  // the same as QuickKeys for every other screen
  EdgesAfter,    // ms after the last quick frame
  CleanAfter,    // frames, 0 = never
  GrayStrength,  // frames toward black, added to each gray's own
  WipeToGray,    // white pushes added or left out when black turns into a gray that is pulled out of it
  WhitePush,     // white pushes that resting white gets in a frame
#endif
  Count
};
constexpr int KNOB_COUNT = static_cast<int>(Knob::Count);

struct KnobInfo {
  const char* key;  // in the saved file
  const char* label;
  const char* subtitle;  // may be null
  const int16_t* values;
  const char* const* names;  // one per value; null: an on/off switch (values 0 and 1)
  uint8_t count;
  uint8_t initial;  // index of what a build without the lab does
};
const KnobInfo& info(Knob knob);
// False for a knob this reader's display chip does not use.
bool available(Knob knob);

int value(Knob knob);
inline bool on(Knob knob) { return value(knob) != 0; }
const char* valueName(Knob knob);
void next(Knob knob);            // the next value, the first after the last
bool set(Knob knob, int value);  // false if it is not one of the knob's values
void reset();

// The last redraws. Recorded on the render task and the display worker.
struct Draw {
  uint32_t atMs;
  uint32_t ms;
  const char* kind;  // a literal
  int32_t amount;    // -1 = not known
};
constexpr size_t LOG_SIZE = 40;
void record(const char* kind, uint32_t ms, int32_t amount);
size_t copyLog(Draw (&out)[LOG_SIZE]);  // newest first
void clearLog();
void formatAmount(const Draw& draw, char* out, size_t size);  // "13% changed", "" when not known

// Start of the program: the drivers report to record() from here on.
void begin();

#if CROSSPOINT_GRAY_UI_4TONE
// Records the time from here to the end of the scope. Inside another one: nothing.
class Timed {
 public:
  explicit Timed(const char* kind, int32_t amount = -1);
  ~Timed();
  Timed(const Timed&) = delete;
  Timed& operator=(const Timed&) = delete;

 private:
  const char* kind_;
  int32_t amount_;
  uint32_t startMs_;
};
#endif

}  // namespace displaylab
#endif
