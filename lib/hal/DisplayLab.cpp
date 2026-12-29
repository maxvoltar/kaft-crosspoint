#include "DisplayLab.h"

#if CROSSPOINT_DISPLAY_LAB
#include <Arduino.h>
#if !defined(SIMULATOR)
#include <DisplayLabHooks.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

namespace displaylab {
namespace {

constexpr int16_t SWITCH[] = {0, 1};
#if CROSSPOINT_GRAY_UI_4TONE
constexpr int16_t FLASH_ABOVE[] = {30, 45, 60, 75, 90};
constexpr const char* FLASH_ABOVE_NAMES[] = {"30%", "45%", "60%", "75%", "90%"};
constexpr int16_t CLEAN_AFTER[] = {100, 200, 300, 500, 0};
constexpr const char* CLEAN_AFTER_NAMES[] = {"1 screen", "2 screens", "3 screens", "5 screens", "Never"};
constexpr int16_t LIFT[] = {1, 2, 3, 4};
constexpr const char* LIFT_NAMES[] = {"1 (darkest)", "2", "3", "4 (lightest)"};

constexpr KnobInfo KNOBS[] = {
    {"calm_redraws", "Calm redraws", "Only what changes is redrawn", SWITCH, nullptr, 2, 1},
    {"scroll_flash", "Flash when scrolling", "Off: one flash after you stop", SWITCH, nullptr, 2, 1},
    {"flash_above", "Flash when this much changes", "In calm redraws only", FLASH_ABOVE, FLASH_ABOVE_NAMES, 5, 2},
    {"clean_after", "Full clean after", "Small changes added up, calm only", CLEAN_AFTER, CLEAN_AFTER_NAMES, 5, 1},
    {"light_lift", "Light gray", "In calm redraws only", LIFT, LIFT_NAMES, 4, 1},
    {"dark_lift", "Dark gray", "In calm redraws only", LIFT, LIFT_NAMES, 4, 0},
};
#else
constexpr int16_t EDGES_AFTER[] = {500, 1000, 2000, 3000, 5000};
constexpr const char* EDGES_AFTER_NAMES[] = {"0.5 s", "1 s", "2 s", "3 s", "5 s"};
constexpr int16_t CLEAN_AFTER[] = {0, 10, 20, 50, 100};
constexpr const char* CLEAN_AFTER_NAMES[] = {"Never", "10 redraws", "20 redraws", "50 redraws", "100 redraws"};
constexpr int16_t GRAY_STRENGTH[] = {-2, -1, 0, 1, 2};
constexpr const char* GRAY_STRENGTH_NAMES[] = {"Lightest", "Lighter", "Normal", "Darker", "Darkest"};
constexpr int16_t WIPE[] = {-3, -2, -1, 0, 1, 2};
constexpr const char* WIPE_NAMES[] = {"-3", "-2", "-1", "Normal", "+1", "+2"};
constexpr int16_t WHITE_PUSH[] = {2, 1, 0};
constexpr const char* WHITE_PUSH_NAMES[] = {"Normal", "Half", "Off"};

constexpr KnobInfo KNOBS[] = {
    {"quick_keys", "Quick key presses", "Smooth edges come later", SWITCH, nullptr, 2, 1},
    {"overlap_keys", "Overlapping key presses", "Needs quick key presses", SWITCH, nullptr, 2, 1},
    {"quick_screens", "Quick menus and screens", "Smooth edges come later", SWITCH, nullptr, 2, 1},
    {"edges_after", "Smooth edges after", nullptr, EDGES_AFTER, EDGES_AFTER_NAMES, 5, 2},
    {"clean_after", "Full clean after", "Never while you type", CLEAN_AFTER, CLEAN_AFTER_NAMES, 5, 0},
    {"gray_strength", "Gray strength", nullptr, GRAY_STRENGTH, GRAY_STRENGTH_NAMES, 5, 2},
    {"wipe_to_gray", "Wipe from black to gray", "Too weak leaves dark text, too strong light", WIPE, WIPE_NAMES, 6, 3},
    {"white_push", "Push to white", "For white that does not change", WHITE_PUSH, WHITE_PUSH_NAMES, 3, 0},
};
#endif
static_assert(sizeof(KNOBS) / sizeof(KNOBS[0]) == KNOB_COUNT);

// Written by the loop task, read by the render task.
std::atomic<uint8_t> chosen[KNOB_COUNT];

portMUX_TYPE logLock = portMUX_INITIALIZER_UNLOCKED;
Draw entries[LOG_SIZE];
size_t entryCount = 0;
size_t nextEntry = 0;

void apply() {
#if CROSSPOINT_GRAY_UI_4TONE && !defined(SIMULATOR)
  freeink::displaylab::liftLightFrames = static_cast<uint8_t>(value(Knob::LightLift));
  freeink::displaylab::liftDarkFrames = static_cast<uint8_t>(value(Knob::DarkLift));
#endif
}

#if !CROSSPOINT_GRAY_UI_4TONE && !defined(SIMULATOR)
void driverDrew(const char* kind, const uint32_t ms, const uint32_t pixels) {
  record(kind, ms, pixels > 0 ? static_cast<int32_t>(pixels) : -1);
}
#endif

}  // namespace

const KnobInfo& info(const Knob knob) { return KNOBS[static_cast<size_t>(knob)]; }

bool available(const Knob knob) {
#if CROSSPOINT_GRAY_UI_4TONE
  // The UC8279 gives both grays one shared dose, from its own table.
  if (knob == Knob::LightLift || knob == Knob::DarkLift) {
    return display.getController() == HalDisplay::Controller::UC8179;
  }
#endif
  return true;
}

int value(const Knob knob) { return info(knob).values[chosen[static_cast<size_t>(knob)].load()]; }

const char* valueName(const Knob knob) {
  const KnobInfo& k = info(knob);
  return k.names ? k.names[chosen[static_cast<size_t>(knob)].load()] : nullptr;
}

void next(const Knob knob) {
  auto& index = chosen[static_cast<size_t>(knob)];
  index = static_cast<uint8_t>((index + 1) % info(knob).count);
  apply();
}

bool set(const Knob knob, const int value) {
  const KnobInfo& k = info(knob);
  const int16_t* const found = std::find(k.values, k.values + k.count, value);
  if (found == k.values + k.count) return false;
  chosen[static_cast<size_t>(knob)] = static_cast<uint8_t>(found - k.values);
  apply();
  return true;
}

void reset() {
  for (int i = 0; i < KNOB_COUNT; ++i) chosen[i] = KNOBS[i].initial;
  apply();
}

void record(const char* kind, const uint32_t ms, const int32_t amount) {
  const Draw draw{static_cast<uint32_t>(millis()), ms, kind, amount};
  portENTER_CRITICAL(&logLock);
  entries[nextEntry] = draw;
  nextEntry = (nextEntry + 1) % LOG_SIZE;
  entryCount = std::min(entryCount + 1, LOG_SIZE);
  portEXIT_CRITICAL(&logLock);
}

size_t copyLog(Draw (&out)[LOG_SIZE]) {
  portENTER_CRITICAL(&logLock);
  const size_t count = entryCount;
  for (size_t i = 0; i < count; ++i) out[i] = entries[(nextEntry + LOG_SIZE - 1 - i) % LOG_SIZE];
  portEXIT_CRITICAL(&logLock);
  return count;
}

void clearLog() {
  portENTER_CRITICAL(&logLock);
  entryCount = 0;
  portEXIT_CRITICAL(&logLock);
}

void formatAmount(const Draw& draw, char* out, const size_t size) {
  if (size == 0) return;
  out[0] = '\0';
  if (draw.amount < 0) return;
  snprintf(out, size, CROSSPOINT_GRAY_UI_4TONE ? "%ld%% changed" : "%ld pixels", static_cast<long>(draw.amount));
}

void begin() {
  reset();
#if !CROSSPOINT_GRAY_UI_4TONE && !defined(SIMULATOR)
  freeink::displaylab::onDraw = driverDrew;
#endif
}

#if CROSSPOINT_GRAY_UI_4TONE
namespace {
std::atomic<int> depth{0};
}

Timed::Timed(const char* kind, const int32_t amount) : kind_(kind), amount_(amount), startMs_(millis()) { ++depth; }
Timed::~Timed() {
  if (--depth == 0) record(kind_, static_cast<uint32_t>(millis()) - startMs_, amount_);
}
#endif

}  // namespace displaylab
#endif
