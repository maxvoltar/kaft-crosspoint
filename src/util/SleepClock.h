#pragma once

class GfxRenderer;

// Kaft's sleep clock: hours above minutes filling the sleep screen, the same design as Kaft for
// KOReader (there it can also show the book's cover inside the digits; the X4 Pro does not). Only on devices that wake
// themselves from deep sleep with a battery-backed clock: the X4 Pro (the Metalio Plus powers off instead). The
// simulator draws it but does not wake.
#if defined(SIMULATOR) || FREEINK_DEVICE_X4PRO
#define KAFT_SLEEP_CLOCK 1
#else
#define KAFT_SLEEP_CLOCK 0
#endif

namespace sleepclock {

// True where the Clock sleep screen is offered.
bool supported();

// Draws the clock for the time now and shows it. False when the time cannot be read; nothing is
// drawn then.
bool drawForSleep(const GfxRenderer& renderer);

// Right before deep sleep: while the clock is on screen, also wake at the next minute.
void armWake();

// First thing at boot. A wake by the clock's timer redraws the digits that changed and sleeps
// again without starting the rest of the firmware. Returns for every other start.
void wakeIfDue();

// The clock is no longer on screen (a normal start, another sleep screen).
void stop();

}  // namespace sleepclock
