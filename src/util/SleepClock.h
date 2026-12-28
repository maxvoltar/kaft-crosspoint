#pragma once

class GfxRenderer;

// Kaft's sleep clock: hours above minutes filling the sleep screen, the same design as Kaft for
// KOReader. It can also show the book's cover inside the digits. Only on devices that
// wake themselves from deep sleep with a battery-backed clock. The Plus deep sleeps only for this
// clock (HalPowerManager::sleepWithRailsOn); its other sleep screens cut the power. The simulator
// draws the clock but does not wake.
#if defined(SIMULATOR) || FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_METALIO_EINK4_PLUS
#define KAFT_SLEEP_CLOCK 1
#else
#define KAFT_SLEEP_CLOCK 0
#endif

namespace sleepclock {

// True where the Clock sleep screen is offered.
bool supported();

// True where the clock can show the book's cover inside the digits (16-level and four-tone
// panels).
bool coverSupported();

// The box the four digits fill together, inside the Screen offset: the cover is scaled to fill it.
// Panel px: call inside a PhysicalScope.
void digitsArea(const GfxRenderer& renderer, int& x, int& y, int& width, int& height);

// Draws the clock for the time now and shows it. False when the time cannot be read; nothing is
// drawn then. withCover: renderer.gray16Image() holds the cover, placed over digitsArea().
bool drawForSleep(const GfxRenderer& renderer, bool withCover = false);

// Right before deep sleep: while the clock is on screen, also wake at the next minute.
void armWake();

// First thing at boot. A wake by the clock's timer redraws the digits that changed and sleeps
// again without starting the rest of the firmware. Returns for every other start.
void wakeIfDue();

// A deep-sleep wake that is neither the timer nor the power key: while the clock is on screen,
// sleep again until its next minute. Returns otherwise.
void resleepIfActive();

// The clock is no longer on screen (a normal start, another sleep screen).
void stop();

}  // namespace sleepclock
