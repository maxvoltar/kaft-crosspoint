#pragma once

#include <DisplayLab.h>

#if CROSSPOINT_DISPLAY_LAB
namespace displaylab {

// On the card's root, so that it is easy to find from a computer.
constexpr const char* FILE_PATH = "/display-lab.json";

// The knobs and the redraw log. The knobs are read back at the next start.
bool saveToCard();
void loadFromCard();

}  // namespace displaylab
#endif
