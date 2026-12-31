#include "SideSwipeLight.h"

#include <GfxRenderer.h>
#include <HalFrontlight.h>

#include <algorithm>
#include <cstdlib>

#include "AutoWarmth.h"
#include "CrossPointSettings.h"
#include "LightSteps.h"
#include "MappedInputManager.h"
#include "SlideSwitch.h"

void SideSwipeLight::move(const GfxRenderer& renderer, const int x, const int y) {
  const int steps = swipe.move(x, y, renderer.getScreenWidth(), renderer.getScreenHeight(), [](const auto side) {
    if (side == SideSwipe::Side::Left)
      return Frontlight.isOn() || !slideSwitchOwnsLight() ? lightsteps::BRIGHTNESS_COUNT : 0;
    // Nothing to see while the light is off, and nothing to set while the auto warmth schedule does.
    return Frontlight.isOn() && Frontlight.hasColorTemperature() && autowarmth::target() < 0
               ? 100 / lightsteps::WARMTH_STEP + 1
               : 0;
  });
  if (steps == 0) return;
  const bool up = steps > 0;
  int left = std::abs(steps);
  if (swipe.activeSide() == SideSwipe::Side::Right) {
    uint8_t warmth = Frontlight.warmth();
    while (left-- > 0) warmth = lightsteps::nextWarmth(warmth, up);
    if (warmth == Frontlight.warmth()) return;
    Frontlight.setWarmth(warmth);
    SETTINGS.frontlightWarmth = warmth;
  } else {
    // 0% is the light off, except where a slide switch turns it on and off.
    const uint8_t now = Frontlight.isOn() ? Frontlight.brightness() : 0;
    uint8_t next = now;
    while (left-- > 0) next = lightsteps::nextBrightness(next, up);
    if (slideSwitchOwnsLight()) next = std::max(lightsteps::MIN_LIT, next);
    if (next == now) return;
    if (!changed) restore = std::max(lightsteps::MIN_LIT, Frontlight.brightness());
    // Off first: a light going out doesn't jump to the level it keeps for when it comes back on.
    if (next == 0) Frontlight.setOn(false);
    SETTINGS.frontlightBrightness = next > 0 ? next : restore;
    Frontlight.setBrightness(SETTINGS.frontlightBrightness);
    if (next > 0) Frontlight.setOn(true);
    SETTINGS.frontlightOn = next > 0 ? 1 : 0;
  }
  changed = true;
}

// Saved once, when the finger is lifted.
void SideSwipeLight::end() {
  if (changed) {
    SETTINGS.saveToFile();
    changed = false;
  }
  swipe.reset();
}

bool SideSwipeLight::handle(const MappedInputManager& mappedInput, const GfxRenderer& renderer) {
  if (!SETTINGS.sideSwipes || !mappedInput.hasTouch() || !Frontlight.present()) return false;
  int x = 0;
  int y = 0;
  if (mappedInput.isScreenTouchHeld(x, y)) {
    move(renderer, x, y);
    return swipe.active();
  }
  // A flick can be over before the finger was seen moving: its two ends tell the same.
  int endX = 0;
  int endY = 0;
  if (mappedInput.swipeEnds(x, y, endX, endY)) {
    if (swipe.idle()) move(renderer, x, y);
    move(renderer, endX, endY);
  }
  const bool ours = swipe.active();
  end();
  return ours;
}
