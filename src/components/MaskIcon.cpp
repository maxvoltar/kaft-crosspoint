#include "MaskIcon.h"

#include <GfxRenderer.h>

#include <cmath>

int physicalToLogical(const GfxRenderer&, const int px) {
  return static_cast<int>(lroundf(static_cast<float>(px) / KAFT_REFERENCE_UI_SCALE));
}

int designToLogical(const GfxRenderer& renderer, const int px) { return physicalToLogical(renderer, px * 2); }
