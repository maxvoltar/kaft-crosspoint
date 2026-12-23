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
Kaft gray is a tone the X4 Pro can show (dark gray only in Direct frames, see
below).

- **Kaft screens** are drawn as gray frames, then converted to the panel's four
  tones in `GfxRenderer::displayGray4Frame` (`writeGray4Planes`, one table
  lookup per level, `kGray4Bits`). This code is in
  `lib/GfxRenderer/GfxRendererGray4.cpp`, so it and the Metalio's 16-level
  code in `GfxRenderer.cpp` do not change the same file. Each frame takes one
  of these paths:
  - **One pass** (most frames): the same one-pass path book pages take, with
    its own 23-frame waveform, in about 0.9 s with no flash
    (`setUiOnePassGray`, SDK `Uc8179Driver::displayTextPage` with `kUiGray`;
    book pages keep the stock reading waveforms). UI frames show one light gray; Kaft's dark
    gray shows as black. Their gray first drives the pixel fully white, then
    two frames toward black, so nothing old shows through it.
  - **Direct** (about 1.7 s): all four tones from a clean start, with one full
    flash. A new screen takes it when no earlier frame is recorded, as does
    any clean refresh.
  - One pass leaves a faint ghost where black or dark gray turns light. The renderer
    counts those pixels since the last Direct frame (`ghostDebt_`); once a
    frame would take the count past 20% of the panel (`kGhostDebtPercent`),
    that frame is Direct instead, much as e-readers flash every few pages. A
    frame with no changed pixel is not sent.
  - Each drive of a gray pixel leaves charge in the glass, and a lasting ghost
    of gray areas builds up if every UI frame drives all of them again. A
    pixel that stays gray from the last UI frame is held, not driven
    (SDK `X4ProTextAa::composeUiGray`, the hold row without a white kick).
    A balanced gray (as many frames toward black as toward white) was tried
    instead: light grays turned mid-gray and old screens showed through.
  - A scroll step never flashes. Once the count is past the limit, one Direct
    frame follows about 1.2 s after the last step (`kScrollSettleMs`,
    `ActivityManager::loop`). kaft.md's "a scroll step is one fast refresh"
    holds for the steps.
  - Driver speed-ups: after a Direct frame the controller is reset and powered
    on at once, so the next frame does not wait for it. The SDK itself returns
    from a one-pass frame while its waveform runs, and restores the shown
    frame into RAM only when a B/W refresh needs it (`_textAaRestoreOwed`); a
    B/W refresh after a UI frame keeps the non-flashing transition, where one
    after a book page outside the reader takes a Half refresh.
  - Without the one-pass path (an X4 Pro build whose PSRAM allocation failed),
    a change in more than 26% of the panel (`kDirectChangedPixelsPercent`)
    takes Direct and a smaller one the overlay path: a differential B/W base,
    then a gray pass, continuing from the Direct frame's base
    (`resumeAfterDirectGray`).
- **Opening an EPUB book** clears the panel to white with one Direct frame
  (`GfxRenderer::cleanGray4ToWhite`, from `ReaderActivity::create` and
  `EpubReaderActivity::renderContents`); the first page then takes one pass,
  with no second flash. The reader's own clean refresh did not remove ghosts of
  gray UI.
- **Book covers** in the library list and grid are kept in PSRAM once drawn,
  on the X4 Pro only for now (`RowCover` in `KaftList.cpp`, 16 boxes, until
  reboot), so scrolling does not read them from the card again. A row cut off
  at the list's edge reuses a kept cover but is not kept itself.
- **Light icons keep their shape.** A light gray icon's soft edge would round
  to paper, so on this panel its edge pixels take the full light tone
  (`plotCoverage`); light icons keep their stroke width.
- **Wi-Fi off, Wi-Fi not connected and Bluetooth off are light gray** in the
  status bar, as on the Plus. Dark gray is easier to see, but one-pass frames
  show it as black, the same as Bluetooth connected or full Wi-Fi signal.
  Bluetooth waiting for a remote is dark gray, so it still shows as black.
- **The veil behind a sheet** is 20%, not the design's 30%
  (`KaftShade::SHEET_VEIL`): 30% turns light gray plates dark, so black.
- **The locked warmth slider** (auto warmth on) has paper text over its filled
  part, which one-pass frames show as black.
- **UI is never dithered.** Book covers are the exception: on a four-tone panel
  they are dithered between the four tones (`recordBitmapGray`, and
  `drawGrayImage` for the Reading tab's kept covers), so they keep their
  shading.
- **Book pages** keep CrossPoint's path, tuned for this panel: a
  black-and-white page, then a gray pass that smooths text edges. Kaft's
  progress bar is black in the black-and-white page; its light track is
  painted in the smoothing pass (`fillRoundedOverlayGray`,
  `StatusBarExtras::overlayGrayTrack`). With text smoothing off, the bar is a
  thin black line with a black fill.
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
- UI fonts keep their glyph caches between screens on the X4 Pro only, for
  now (`TtfEpdFont::setKeepResident`, set in `SdCardFontSystem.cpp`): freeing them
  frees no internal memory, and redrawing every glyph cost each screen up to
  300 ms.
- At a UI scale other than 1.0, built-in fonts are enlarged by
  `lib/GfxRenderer/ScaledFont.cpp`. It reads glyphs through `glyphAt()`,
  because the build packs built-in glyph tables.

## Input and timing

- Touch waits 400 ms before showing a pressed state on the X4 Pro (240 ms on
  the Plus), as its pressed-state frame is slower to draw
  (`MappedInputManager.h`).
- The panel's SPI clock is 20 MHz (`displaySpiHz` in `BoardConfig.h`).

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
(`src/network/FirmwareBoardTag.cpp`), so it picks this file. The README says
some X4 Pro screens can be slow to change.

## Open

- **Speed.** A UI change takes about 0.9 s, of which the panel's waveform is
  about 650 ms and cannot be shortened without a different waveform (shorter
  and balanced ones were tried and rejected on the device); drawing is
  70-250 ms.
  The 20% ghost limit is tuned on the device and can be moved either way.
- **Glass size.** 4.26" is the Xteink X4 family's size, not confirmed for the
  X4 Pro. At 4.3" the density is 217 and the scale stays 1.1.
- **Other PSRAM boards** get Kaft too, but only the Plus and the X4 Pro have a
  `pixelsPerInch` and a matched scale.
