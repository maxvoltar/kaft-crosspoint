#pragma once

#include <cstdint>
#include <functional>

#include "components/UiAppHost.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;

// Per-row inputs of drawThemedRowList. Unset callbacks mean no icon.
struct ThemedRowOptions {
  std::function<UIIcon(int index)> icon;          // leading icon of row `index`
  std::function<UIIcon(int index)> trailingIcon;  // trailing icon of row `index`
  std::function<bool(int index)> valueMedium;     // row `index` draws its value in Medium
  std::function<bool(int index)> muted;           // row `index` in the secondary gray
  // Cover of row `index`; sets `path` to its thumb when it returns Art.
  std::function<BaseTheme::ListRowSpec::Cover(int index, const char*& path)> cover;
  // Covers behind that one, and the count, of a row that stands for several books.
  std::function<void(int index, BaseTheme::ListRowSpec& spec)> stack;
  // Action of a tap on a part of a row: a segment or a star (value = its index; one such row per list), or the
  // `into` cell (value = the row's own).
  freeink::ui::ActionId partAction = freeink::ui::NO_ACTION;
  uint8_t subtitleLines = 2;                      // wrap limit of a row subtitle (1 truncates)
  bool partialRow = false;                        // draw a clipped preview of a row that does not fit
};

// Kaft list screens (BaseTheme::hasRowList): the content area under the header, flush with it and
// running to the bottom bezel inset (the designs have no hint bar).
void setThemedListMargins(const GfxRenderer& renderer, UiAppHost::UiScreen& screen);

// Whole rows of height `pitch` covered by a swipe of `travel` pixels, at least
// one and at most the `pageRows` on screen.
int rowsForSwipeTravel(int travel, int pitch, int pageRows);

// Sizes the rows of `props` for the theme's designed rows. Returns false, and
// leaves `props` alone, when the theme has no row list.
bool prepareThemedRowList(const GfxRenderer& renderer, freeink::ui::ListProps& props);

// Draws the visible themed rows of `props` (call only after
// prepareThemedRowList() returned true), with one hit rect per fully drawn row, the selection
// highlight, the viewport feedback to props.nav and the scroll indicator.
// Returns the average height of the fully drawn rows (0 when none).
int drawThemedRowList(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const freeink::ui::ListProps& props,
                       const ThemedRowOptions& options);
