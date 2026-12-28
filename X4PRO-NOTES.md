# Kaft on the Xteink X4 Pro

How Kaft runs on the X4 Pro next to the Metalio E-Ink 4 Plus, from one
codebase. THEME-NOTES.md maps each Kaft change to its code; this file explains
the X4 Pro specifics and what is still open.

| | Metalio E-Ink 4 Plus | Xteink X4 Pro |
|---|---|---|
| Chip | ESP32-S31, 16 MB PSRAM | ESP32-S3, 8 MB PSRAM |
| Panel | 1216 x 684, 16 grays | 800 x 480 (UC8179), 4 tones |
| Pixels per inch | 297 (4.7") | 219 (4.26", not yet confirmed) |
| UI scale | 1.5 | 1.1 |
| PlatformIO env | `metalio_eink4_plus` | `x4pro` |

## Same physical size

Each board's UI scale follows its pixel density, so a 40 design px row is about
6.8 mm tall on both readers. Kaft converts design px with the Plus's scale as
the reference (`KAFT_REFERENCE_UI_SCALE` in `src/components/MaskIcon.h`). The
board values `pixelsPerInch` and `uiScale` live in the SDK's `BoardConfig.h`.

Screens fit the smaller display by showing less, not by shrinking: lists show
fewer rows on screen, and the reading shelf checks the width as well as the
height (`KaftLibrary.cpp`). The crash panel keeps its height and gives up space
above it (`CrashActivity.cpp`).

The X4 Pro's bezel covers the top 9 panel rows, so its `headerOffsetY` is 7.
That moves the header status line down on every screen that uses the shared
header band, including the reader menu sheet (`ReaderToolbarUi.cpp`).

## Four tones

Kaft's grays are named tokens (`KaftShade` in `src/components/KaftShade.h`).
Each token has a 16-gray value for the Plus and a four-tone value (0, 5, 10,
15) for the X4 Pro, picked at build time by `CROSSPOINT_GRAY_UI_4TONE`, so each
Kaft gray is a tone the X4 Pro can show.

- **Kaft screens** are drawn as gray frames, then converted to the panel's four
  tones in `GfxRenderer::displayGray4Frame`, in one of two ways:
  - A new screen, a big change or a clean refresh uses the panel's Direct gray
    waveform: all four tones in one clean pass, but the whole screen flashes.
  - A small change on the same screen (a tap, a highlight, a key, a slider
    step) uses the overlay path: a differential black-and-white base, then a
    gray pass. No flash. Over a big change it would leave a ghost of the old
    screen in gray areas, which is why big changes take Direct.
  - "Big" means more than `kDirectChangedRowsPercent` (25%) of panel rows
    changed, from one checksum per row of the last frame shown
    (`smallGray4Change`). Any other panel update (a book page, the sleep
    screen) resets the checksums, so the next Kaft frame takes Direct.
  - After a Direct frame, the driver keeps that frame's black-and-white base
    (`resumeAfterDirectGray` in the SDK's `Uc8179Driver.cpp`), so the next
    overlay frame continues from it instead of a full clear.
  - A scroll step moves most rows, so by row count it would take Direct. Lists
    mark their scroll steps instead (`GfxRenderer::markScrollFrame`, when the
    view of the same list moved: the shared list, the Wi-Fi list, option
    sheets), and those take the overlay path, so scrolling does not flash.
    About 1.2 s after the last step (`kScrollSettleMs`), `ActivityManager::loop`
    asks for one Direct frame, which flashes once to clear what the overlay
    steps left on the panel. kaft.md's "a scroll step is one fast refresh"
    holds for the steps; the clean-up frame comes after them.
- **Inverted colors** use the same four tones and the same two paths. The panel driver
  takes no grays from an inverted display, so `displayGray4Frame` turns the tones over
  itself and shows the frame with the inversion held (`FreeInkDisplay::holdInversion`).
  Before this, inverted screens were black and white only, with dithered plates and
  hard edges. Inverted book pages still are black and white.
- **Light icons keep their shape.** A light gray icon's soft edge would round
  to paper, so on this panel its edge pixels take the full light tone
  (`plotCoverage`); light icons keep their stroke width.
- **UI is never dithered.** Book covers are the exception: on a four-tone panel
  they are dithered between the four tones (`recordBitmapGray`, and
  `drawGrayImage` for the Reading tab's kept covers), so they keep their
  shading. The dither aims at how light the panel's tones really are
  (`imageGrayLevels`, `ditherPanelLevel`), not at even steps.
- **The gray pass is what makes the grays.** Every gray is first drawn black, then the
  pass lightens it, which is why a small change looks darker for a moment. Without the
  pass there are no gray plates, smooth edges or cover shading.
- **Book pages** keep CrossPoint's path, tuned for this panel: a
  black-and-white page, then a gray pass that smooths text edges. Kaft's
  progress bar is black in the black-and-white page; its light track is
  painted in the smoothing pass (`fillRoundedOverlayGray`,
  `StatusBarExtras::overlayGrayTrack`).
- **Reader menu sheet**: while it is open, the page is drawn into the sheet's
  gray frame instead of being shown first, so changing a setting does not show
  the bare page and flash.

## Fonts

- The UI font and the built-in reading font are Allo on both readers
  (`CROSSPOINT_ALLO_ONLY_UI` in `src/BoardFontSizes.h`).
- The reader's Font size sheet shows real points on both readers
  (`src/ReaderFontSizes.*`): "12pt" looks like 12pt printed on paper. The stored
  setting keeps CrossPoint's unit, so a reader's text size does not change
  after updating. The smallest size is about 4 real points on each board.
  The built-in Allo takes every stored size from 12 to 18
  (`BUILTIN_READER_SIZES`), so the X4 Pro steps 8, 9, 10, 11, 12 pt.
- At a UI scale other than 1.0, built-in fonts are enlarged by
  `lib/GfxRenderer/ScaledFont.cpp`. It reads glyphs through `glyphAt()`,
  because the build packs built-in glyph tables.

## Input and timing

- Touch waits 400 ms before showing a pressed state on the X4 Pro (240 ms on
  the Plus), as its pressed-state frame is slower to draw
  (`MappedInputManager.h`).
- The panel's SPI clock is 20 MHz (`displaySpiHz` in `BoardConfig.h`).

## Sleep clock

The X4 Pro has the Clock sleep screen, as the Plus does, with the book
cover in the digits as an option. It uses ESP32-S3 deep sleep and the BM8563
clock. Every minute an ESP timer wakes it;
`sleepclock::wakeIfDue` (first thing in `setup()`) redraws the digits that
changed with a fast black-and-white refresh and a short gray pass for smooth
edges, then sleeps again without starting the rest of the firmware. Once an
hour it takes a half refresh against ghosting. See "Sleep clock" in `THEME-NOTES.md`.

To check on the device: how long a wake takes and what it costs a day, the
timer's drift (the ESP's RC clock can be a few percent off; it aims a second
past the minute), that the update after a reset leaves no ghost and does not
flash the whole screen, that the edges of digits that did not change keep the
same gray over an hour, and that the power key still wakes it normally. With
the book cover in the digits: that the cover joins up across old and new
digits, and what the card read every minute costs the battery.

## Building

The X4 Pro uses a different platform version from the Plus. Build it in its own
PlatformIO folder, so the Plus toolchain is never touched:

```bash
PLATFORMIO_CORE_DIR=~/.platformio-x4pro pio run -e x4pro
```

Add `-t upload` to flash. Never run two builds at the same time.

## Releases

The "Kaft release" workflow builds the `x4pro` env next to the Plus and
attaches `kaft-<version>-x4pro.bin` and `LICENSE-x4pro`. `scripts/git_branch.py`
gives it the `[kaft]` version, like the Plus. Like the Plus, the env has no
`CROSSPOINT_WAIT_FOR_USB_SERIAL`, so boot does not wait 250 ms for a USB
serial monitor. The updater asks for
`kaft-<tag>-<board tag>.bin`, and the X4 Pro's board tag is `x4pro`
(`src/network/FirmwareBoardTag.cpp`), so it picks this file. The README calls
the X4 Pro experimental while it is slow.

## Open

- **Speed.** Every Kaft frame used to be a flashing Direct frame; small
  changes now take the faster overlay path. If screens still feel slow,
  library loading is the next suspect. The 25% threshold is to be tuned on
  the device.
- **Glass size.** 4.26" is the Xteink X4 family's size, not confirmed for the
  X4 Pro. At 4.3" the density is 217 and the scale stays 1.1.
- **Other PSRAM boards** get Kaft too, but only the Plus and the X4 Pro have a
  `pixelsPerInch` and a matched scale.
