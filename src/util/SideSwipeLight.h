#pragma once

#include <cstdint>

#include "SideSwipe.h"

class GfxRenderer;
class MappedInputManager;

// Side swipes (SETTINGS.sideSwipes): a finger sliding along the left side changes the brightness, along the
// right side the warmth. For screens where up and down does nothing else: a book's page and the Reading shelf.
class SideSwipeLight {
 public:
  // Call once per loop. True while it owns the touch, the release included.
  bool handle(const MappedInputManager& mappedInput, const GfxRenderer& renderer);
  // Saves an unfinished swipe; call when the screen closes.
  void end();
  // Keeps the processor at full speed during a slow slide (Activity::preventAutoSleep).
  bool active() const { return swipe.active(); }

 private:
  SideSwipe swipe;
  bool changed = false;
  uint8_t restore = 0;  // the brightness before this swipe, kept when it turns the light off
  void move(const GfxRenderer& renderer, int x, int y);
};
