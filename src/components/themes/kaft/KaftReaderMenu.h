#pragma once

// Kaft reader menu pieces, from the Figma reader menu frames (342x608 design
// px). They draw with GfxRenderer and take logical rects; ReaderToolbarUi lays
// them out and registers the touch targets. Gray levels: 0 paper, 1 plate
// (#d0cec9), 3 divider (#b8b6b2), 10 secondary text (#5c5b59).

#include "components/MaskIcon.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;

// Design px to logical px (designToLogical).
int kaftReaderPx(const GfxRenderer& r, int px);

// Dims everything above `bottom` by the 30% overlay. Gray frames only: a
// 1-bit frame has no dim to draw.
void kaftReaderVeil(const GfxRenderer& r, int bottom);

// Paper band for the header and sheets (surface/default).
void kaftReaderPaper(const GfxRenderer& r, const Rect& rc);

// Square tile: 24 px icon, label (Medium 14), optional second line (secondary).
void kaftReaderTile(const GfxRenderer& r, const Rect& rc, const MaskArt* icon, const char* label, const char* sub);

// Sub-sheet header: back chevron button on the left, title (SemiBold 18), divider.
// rc is the whole header block (kaftReaderSubHeaderHeight tall). `value` is an
// optional secondary text on the right (Go to %: "17%").
int kaftReaderSubHeaderHeight(const GfxRenderer& r);
Rect kaftReaderBackRect(const GfxRenderer& r, const Rect& header);
void kaftReaderSubHeader(const GfxRenderer& r, const Rect& rc, const char* title, const char* value = nullptr);

// Slider row for Go to %: [-] [track] [+], 16 px padding, 40 px controls, divider below if asked.
// The track fills from the left with a dark thumb that carries the value.
int kaftReaderSliderHeight(const GfxRenderer& r);
void kaftReaderSliderRects(const GfxRenderer& r, const Rect& rc, Rect& minus, Rect& track, Rect& plus);
void kaftReaderSlider(const GfxRenderer& r, const Rect& rc, int value, bool divider);

// Row: label left (SemiBold 15), value right (secondary). Divider below unless last.
int kaftReaderRowHeight(const GfxRenderer& r);
void kaftReaderRow(const GfxRenderer& r, const Rect& rc, const char* label, const char* value, bool divider);

// 40x24 toggle pill at the right edge of `rc`, vertically centred.
void kaftReaderToggle(const GfxRenderer& r, const Rect& rc, bool on);
// Rect of the toggle inside a row rect.
Rect kaftReaderToggleRect(const GfxRenderer& r, const Rect& row);

// Radio row for picker sheets: radio circle left, label. Checked = filled.
void kaftReaderRadioRow(const GfxRenderer& r, const Rect& rc, const char* label, bool checked, bool divider);

// Pager plate: chevron left, "Page x of y" centred, chevron right.
void kaftReaderPager(const GfxRenderer& r, const Rect& rc, const char* text, bool prevEnabled, bool nextEnabled);
// Rects of the two chevrons inside a pager rect.
Rect kaftReaderPagerPrevRect(const GfxRenderer& r, const Rect& pager);
Rect kaftReaderPagerNextRect(const GfxRenderer& r, const Rect& pager);

// Full-width plate button with an optional leading icon, label centred.
void kaftReaderButton(const GfxRenderer& r, const Rect& rc, const MaskArt* icon, const char* label);

// Button-cursor outline around a focused target.
void kaftReaderFocus(const GfxRenderer& r, const Rect& rc);
