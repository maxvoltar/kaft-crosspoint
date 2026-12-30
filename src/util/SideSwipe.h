#pragma once

#include <FreeInkUICore.h>

#include <cstdint>
#include <cstdlib>

// Follows one finger on a book's page: up or down along a side moves the light while the finger is down.
// Screen coordinates in, levels to move out; it knows nothing about the light itself.
class SideSwipe {
 public:
  enum class Side : uint8_t { None, Left, Right };

  static constexpr float SIDE_FRAC = 1.0f / 3;  // how much of the width counts as a side, as in KOReader Kaft
  static constexpr float TRAVEL_FRAC = 0.6f;    // of the height, from the lowest level to the highest
  static constexpr int START_PX = 60;           // the SDK's TOUCH_SWIPE_MIN_PX: less can still be a tap

  // The finger is at x, y on a screen of w by h. Returns the levels to go up (or down, negative) since the
  // last call. A side has levels(side) of them, 0 when it does nothing now.
  template <typename Levels>
  int move(const int x, const int y, const int w, const int h, const Levels& levels) {
    if (phase == Phase::Idle) {
      phase = Phase::Watching;
      startX = x;
      startY = y;
      return 0;
    }
    if (phase == Phase::Watching) {
      const int dx = std::abs(x - startX);
      const int dy = std::abs(y - startY);
      if (dx < START_PX && dy < START_PX) return 0;
      if (dy > dx && dy < 2 * dx) return 0;  // slanted: a page turn often starts with such a curve
      phase = Phase::Ignored;
      // The top and bottom edges have swipes of their own.
      const int edge = static_cast<int>(h * freeink::ui::EDGE_SWIPE_TOP_BOTTOM_FRAC);
      if (dy <= dx || startY <= edge || startY >= h - edge) return 0;
      const int sideWidth = static_cast<int>(w * SIDE_FRAC);
      side = startX < sideWidth ? Side::Left : startX >= w - sideWidth ? Side::Right : Side::None;
      const int count = side == Side::None ? 0 : levels(side);
      if (count < 2) return 0;
      phase = Phase::Active;
      pitch = h * TRAVEL_FRAC / (count - 1);
      anchorY = static_cast<float>(startY);
    }
    if (phase != Phase::Active) return 0;
    const int steps = static_cast<int>((anchorY - y) / pitch);
    // Past the last level the finger moves on without effect, and coming back works right away.
    anchorY -= steps * pitch;
    return steps;
  }

  bool idle() const { return phase == Phase::Idle; }
  bool active() const { return phase == Phase::Active; }
  Side activeSide() const { return active() ? side : Side::None; }
  void reset() { phase = Phase::Idle; }

 private:
  // Watching: too little movement to tell. Ignored: this contact is something else.
  enum class Phase : uint8_t { Idle, Watching, Active, Ignored };
  Phase phase = Phase::Idle;
  Side side = Side::None;
  int startX = 0;
  int startY = 0;
  float anchorY = 0;
  float pitch = 1;
};
