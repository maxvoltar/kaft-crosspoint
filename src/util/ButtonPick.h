#pragma once

#include <cstdint>

// Which device button was pressed and let go while a screen waits for one. A button already down when
// the wait starts does not count.
class ButtonPick {
 public:
  enum class Key : uint8_t { None, Up, Down, Shortcut, Power, Home };
  struct Edge {
    bool pressed;
    bool released;
  };

  // `cancel` drops the presses under way.
  Key update(const bool cancel, const Edge up, const Edge down, const Edge shortcut) {
    const Edge edges[] = {up, down, shortcut};
    static constexpr Key keys[] = {Key::Up, Key::Down, Key::Shortcut};
    Key picked = Key::None;
    for (int i = 0; i < 3; ++i) {
      if (edges[i].pressed) armed[i] = true;
      if (edges[i].released && armed[i] && !cancel) picked = keys[i];
      if (edges[i].released || cancel) armed[i] = false;
    }
    return picked;
  }

  void reset() { armed[0] = armed[1] = armed[2] = false; }

 private:
  bool armed[3] = {};
};
