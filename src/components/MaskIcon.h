#pragma once

class GfxRenderer;

// Kaft's sizes are fixed in logical units, the ones the 4 Plus uses at its
// uiScale of 1.5. Each board's uiScale is set from its pixel density, so the
// same logical size measures the same in millimetres on every panel.
constexpr float KAFT_REFERENCE_UI_SCALE = 1.5f;

// 4 Plus panel pixels to logical units.
int physicalToLogical(const GfxRenderer& renderer, int px);
// Kaft design pixels to logical units. One design pixel is two 4 Plus panel
// pixels (the designs are drawn at half that panel's resolution).
int designToLogical(const GfxRenderer& renderer, int px);
