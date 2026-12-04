# Theme notes

A private CrossPoint build for the Metalio E-Ink 4 Plus, with a custom theme
("Kaft", which starts as a copy of Lyra) to design on. Not for upstream.

Built for the 4 Plus or better: features may assume PSRAM, the 16-level gray
UI, .ttf fonts and touch. Only .ttf/.otf fonts are used.

## What this branch adds

- `src/components/themes/kaft/` holds the theme. `KaftTheme.h` has the
  design numbers (`KaftMetrics`), `KaftTheme.cpp` the drawing code.
- The theme is registered as `UI_THEME::KAFT` in `src/CrossPointSettings.h`,
  `src/components/UITheme.cpp` and `src/SettingsList.h`. Its menu label is
  `STR_THEME_KAFT` in `lib/I18n/translations/english.yaml`.
  `src/activities/home/HomeActivity.cpp` loads reading progress for it, as it
  does for Lyra.
- `platformio.simulator.ini` holds the desktop preview setup.
- Experiment: book pages with text smoothing on and no images are drawn as one
  gray frame, as the menus are (`renderContents` in
  `src/activities/reader/EpubReaderActivity.cpp`). Delete that one block to undo.
- UI font size, 75–125% (Settings > Display > UI Font Size):
  `uiFontScale` in `src/CrossPointSettings.h`, applied in
  `src/SdCardFontSystem.cpp` (`rebuildScaledUiFonts`, `scaledUiPointSize`).
- Text weight, Normal to +3 (Settings > Display > UI Text Weight; for books,
  Text Settings > Style > Text Weight): `uiTextWeight` and `readerTextWeight`
  in `src/CrossPointSettings.h`. Only .ttf/.otf fonts get it: FreeType grows
  each outline before it is rasterized (`applyRenderOptions` in
  `lib/EpdFont/TtfEpdFont.cpp`), so edges stay smooth and spacing is kept.
- Menus drawn over a screen keep the gray edges of the text underneath
  (`grayInkCurrent_` in `lib/GfxRenderer/GfxRenderer.h`).
- Status bar: the book progress bar is cut into chapter segments
  (`loadChapterMarks` in `src/activities/reader/EpubReaderActivity.cpp`,
  drawn in `BaseTheme::drawStatusBar`). Page Numbers (Hide, Chapter, Book)
  replaces Chapter Page Count on the same stored key; Book shows estimated
  book pages (`estimatedBookPage`), which settle as more chapters are laid out.
  Books with more than 1000 contents entries get no segments.
- Hide Selection Until Button Press (Settings > Display, touch boards, on by
  default): lists and the home screen show no cursor until Up, Down, Left,
  Right or Confirm is pressed; a touch hides it again. State in
  `src/components/FocusVisibility.h`, set in `src/MappedInputManager.cpp`,
  applied through the shared theme tokens (`src/components/UIThemeTokens.h`).

On the device: Settings > Display > UI Theme > Kaft.

## Tools this needs (already installed on this Mac)

- PlatformIO Core 6.2 or newer, at `~/.local/bin/pio`. Install it with
  `pipx install --python python3.13 platformio`: the build fails on Python 3.15.
- SDL2 for the preview: `brew install sdl2`.

## Pull updates from the main project

The branch `theme` sits on top of `upstream/feat-metalio-eink4plus`, the
4 Plus support from pull request #4277.

```bash
git fetch upstream
git pull --rebase upstream feat-metalio-eink4plus
git submodule update --init --recursive
```

Once #4277 is merged, move the base to `develop`:

```bash
git fetch upstream
git rebase --onto upstream/develop upstream/feat-metalio-eink4plus theme
git submodule update --init --recursive
```

This needs `upstream/feat-metalio-eink4plus` to still point at the commit the
theme was built on (`899f10e7` at the start). If that branch was rewritten or
deleted, use `899f10e7` (or the newest upstream commit under the theme commits,
shown by `git log`) in its place.

After that, update with `git pull --rebase upstream develop`. If a rebase
stops on a conflict, the likely files are the registration files listed above,
plus `platformio.ini` (one line: `extra_configs`).

## Back up to GitHub

The private copy is https://github.com/maxvoltar/crosspoint-theme (remote
`origin`, branch `theme`). After new commits, run `git push`. After pulling
updates from the main project, the history has been rewritten, so run:

```bash
git push --force-with-lease
```

## Build the firmware

```bash
~/.local/bin/pio run -e metalio_eink4_plus
```

The file for the Flash Tools page is
`.pio/build/metalio_eink4_plus/firmware.bin`. The page writes its own matching
bootloader and partition table; do not give it `bootloader.bin` or
`partitions.bin`.

## Run the desktop preview

```bash
CROSSPOINT_SIM_WINDOW_SCALE=0.75 ~/.local/bin/pio run -e simulator_metalio_eink4_plus -t run_simulator
```

- The window shows the 4 Plus screen (684 x 1216). `CROSSPOINT_SIM_WINDOW_SCALE`
  sets its size: 0.75 fits a laptop screen, 1 is full size.
- Click to tap. Esc is Back, Return is Confirm, H is the Home key.
- Books go in `fs_/books/`. `fs_/` is the pretend memory card; delete
  `fs_/.crosspoint/` to reset settings and caches.
- The simulator version is pinned in `platformio.simulator.ini`. If an update
  from the main project stops the preview from building, move that pin to a
  newer commit of https://github.com/crosspoint-reader/crosspoint-simulator.
