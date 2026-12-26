#pragma once

#include <algorithm>

// Fills the screen around a picture with mirrored copies of it, so the picture
// seems to continue past its own edges.

// The picture column (or row) that shows at `offset` from the picture's start:
// 0..size-1 is the picture itself, and every next copy runs the other way.
constexpr int mirroredOffset(const int offset, const int size) {
  const int period = size * 2;
  const int inPeriod = ((offset % period) + period) % period;
  return inPeriod < size ? inPeriod : period - 1 - inPeriod;
}

// Calls copyPixel(toX, toY, fromX, fromY) for every screen pixel outside the
// picture. The source is always inside it, so the copy can run in place.
template <typename CopyPixel>
void forEachMirroredPixel(const int x, const int y, const int width, const int height, const int screenWidth,
                          const int screenHeight, CopyPixel&& copyPixel) {
  // Only the part of the picture on the screen has pixels to copy.
  const int left = std::max(x, 0);
  const int top = std::max(y, 0);
  const int right = std::min(x + width, screenWidth);
  const int bottom = std::min(y + height, screenHeight);
  if (left >= right || top >= bottom) return;

  for (int toY = 0; toY < screenHeight; ++toY) {
    const int fromY = top + mirroredOffset(toY - top, bottom - top);
    const bool pictureRow = toY >= top && toY < bottom;
    for (int toX = 0; toX < screenWidth; ++toX) {
      if (pictureRow && toX == left) toX = right;
      if (toX >= screenWidth) break;
      copyPixel(toX, toY, left + mirroredOffset(toX - left, right - left), fromY);
    }
  }
}
