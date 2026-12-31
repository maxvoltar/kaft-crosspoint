#pragma once

#include <cstddef>
#include <cstdint>

// Makes a light picture readable on a four-tone panel, before it is dithered.
//
// Such a panel has two tones between black and paper, so letters that are only a
// little darker or lighter than what is around them end up as a few loose dots.
// This spreads the tones of a flat picture, darkens a very light one a little, and
// lifts edges from their surroundings. The lighter the picture, the stronger;
// a dark picture is left exactly as it is.
//
// `lum` is 8-bit luminance, 0 = black, `width` bytes a row, changed in place.
// `scratch` is pictureToneScratchBytes() bytes, aligned to 4.
// Returns false when the picture is left alone.
bool toneLightPicture(uint8_t* lum, int width, int height, uint8_t* scratch);

size_t pictureToneScratchBytes(int width, int height);
