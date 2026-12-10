#pragma once

#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// Kaft layout shared by the Settings status and flow screens: a bold heading and a
// short body, centred in the space under the header.

// Space for the message: under the header, above the button band when `withButton`.
Rect statusMessageArea(const GfxRenderer& renderer, bool withButton);

// The bottom band's button (72 design px band, 16 px padding) for a confirm screen.
Rect statusButtonRect(const GfxRenderer& renderer);

// Draws `title` (heading font, bold) and `body` (UI 10) centred in `area`. Either may be
// null. `reserveBelow` logical px under the text are kept free inside the centred block
// (for a progress bar); returns the y where that space starts.
int drawStatusMessage(GfxRenderer& renderer, const Rect& area, const char* title, const char* body,
                      int reserveBelow = 0);

// What the user did on a confirm screen this loop pass.
enum class StatusConfirm : uint8_t { None, Confirm, Cancel };
// Back (button or header back tap) cancels; Confirm or a tap on statusButtonRect() confirms (with
// the touch haptic).
StatusConfirm statusConfirmInput(const GfxRenderer& renderer, MappedInputManager& input);

// Space for the progress bar under a message: the gap above it, the bar and the percent label it
// draws under itself, to pass as `reserveBelow`.
int statusProgressReserve(const GfxRenderer& renderer);

// Draws the bar at `y` (as returned by drawStatusMessage) with 16 design px side padding.
void drawStatusProgress(GfxRenderer& renderer, const Rect& area, int y, int percent);
