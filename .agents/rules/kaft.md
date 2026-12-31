## Working on Kaft

Kaft is a fork of CrossPoint Reader with a user interface designed from
scratch. CrossPoint reads books and drives the hardware; Kaft replaces what
people see and touch. It is made for the Metalio E-Ink 4 Plus; the Xteink X4
Pro is an experimental second device (see `X4PRO-NOTES.md`).

This file is for any agent working on Kaft or on a fork of it. Where it
conflicts with the CrossPoint guidance in the root `AGENTS.md`, this file wins.

### Who it is for

People who want a calm, focused reading device. Kaft is not a toolbox: every
screen should help someone read, find a book, or get back to reading.

### Design philosophy

Most e-reader software copies older e-reader software. Kaft questions each
convention instead. The rule behind every choice: **if a screen, setting or
control does not help someone read, it should not be there.**

- **Your books are the home screen.** The device opens on the book you are
  reading, cover in front. No separate home screen, no tab bar.
- **Made for touch.** Every tappable control is at least 40 design px tall
  (`KaftMetrics::MIN_TOUCH_HEIGHT`). Sheets close with a tap outside, Back, or
  a swipe down; there is no Cancel row. The selection cursor stays hidden
  until a button is pressed.
- **Sheets turn pages, full screens scroll.** A sheet that covers only part of
  the screen turns pages instead of scrolling. A reader menu sheet is at most 60% of the screen
  height in portrait and 80% in landscape; rows that don't fit go to the next
  page with the pager (the bottom row in portrait, the right of the title row
  in landscape), spread evenly over the fewest pages. A list that
  fills the screen from top to bottom (chapters, the Unread and Finished
  shelves) scrolls instead, with no pager. A scroll step is one fast refresh,
  never a full one.
- **One overlay at a time.** Menus, sheets and the control panel never stack. The
  control panel hides an open menu or sheet and brings it back when it closes; a
  sheet opened from a sheet takes its place. Switching is one refresh.
- **The book stays visible.** Reader settings sit over the book, and the book
  updates live as a setting changes, so the reader sees the result, not a
  preview.
- **Preview only where it helps.** A reader menu sheet whose changes you need to
  see on the page (the Font, Spacing & layout and Advanced settings sheets, and
  the pickers that change how the page looks) shows the live, undimmed book with
  no header. Every other sheet (the main menu, navigation, actions, page
  turning, dictionary) shows the status row, the menu header and the dimmed
  book.
- **Real type.** Text uses TrueType: the built-in Allo typeface or any `.ttf`
  or `.otf` on the memory card, including variable fonts. Do not add bitmap
  fonts or `.cpfont` paths for Kaft features.
- **Grays, not dither.** The panel has 16 gray levels. Icons, covers and text
  edges use flat gray tones, never dither patterns. The one exception is the
  sparse black dots that dim the page behind a menu, sheet or the control panel.
- **Quiet, designed moments.** Boot, sleep and error screens are designed
  screens. Sleep shows the book cover first and does background work after.
- **Sentence case everywhere.** UI strings, titles, buttons and docs:
  "Check for updates", not "Check for Updates".
- **Fewer settings.** Prefer one good default over a new option. Adding a
  setting needs a reason a reader would give, not a reason a developer would.
  Reading options live in the reader menu and the control panel, not in
  Settings. Do not add them back there.

### Waiting states

Every visible "please wait" costs a refresh. Kaft has no "Loading" box; use
the status line (`src/components/StatusLine.h`), described in
`THEME-NOTES.md` ("Status line") and `docs/proposals/waiting-states.md`.

- Show nothing for waits under 1 second, unless the work is known to be long.
- One fixed spot: the centre of the header status row on main UI screens (in
  place of the clock), the top margin above the first text line in the reader.
  While a book opens over a screen with a status row, the clock's place.
  Never a box over the content.
- Counts when the length is known ("Making covers · 3 of 10").
- Instant actions confirm on the thing itself (the bookmark corner, the row),
  with no message.
- Copy talks about the reader's own things ("Finding your books", "Preparing
  this chapter"), never "Loading" or "Indexing". Sentence case, short (about 20
  characters), no ellipsis, no full stop. Only "Opening book…" has one.
- Draw a message into the frame that is being drawn anyway (`statusline::set`);
  paint it on its own (`statusline::show`) only for work that blocks.
- Show a full screen only when the person must act (choose, type) or on errors.
- Do not add `drawPopup` calls for Kaft.

### How design work flows

1. A person designs the screen in Figma first. Frames are 342 x 608 design
   px; one design px is two panel px (the panel is 684 x 1216).
2. The agent builds exactly what the design shows: sizes, spacing, type,
   grays, icons. Read the Figma node (sizes, variables, a screenshot) rather
   than guessing from a description.
3. No extra features, settings, labels or states the design does not show.
   If the design is unclear or a state is missing (empty, error, long text,
   other languages), ask the designer. Do not invent an answer.
4. A human tests on the device and gives feedback; the agent fixes and the
   loop repeats.

When a design detail cannot work on the hardware (for example a gray reads
too light on the glass), say so, propose the smallest change, and record the
reason next to the code or in `THEME-NOTES.md`.

### Hardware realities

- A full e-ink refresh takes about a second. Every extra refresh is visible
  and costs battery. Draw each change once; do not clear and redraw, and do
  not refresh for state the reader cannot see.
- Before you change drawing, refreshes, waveforms or tap feedback, read
  [docs/eink-refresh.md](../../docs/eink-refresh.md): the drawing rules, what each
  reader does, how other e-ink software does it, and what was tried and turned
  down. Add what you learn there.
- Kaft targets the Metalio E-Ink 4 Plus (ESP32-S31, touch, 16 grays,
  PSRAM). Features may assume these. The X4 Pro (experimental) has 4 grays and
  a smaller screen; it gets fixes when they are cheap but does not block a
  release. Kaft does not support CrossPoint's other devices, but other board
  builds must still compile: `UITheme` falls back to
  the plain `BaseTheme` without PSRAM.
- Internal RAM is still small even with PSRAM. Put large buffers (fonts,
  covers, caches) in PSRAM and budget internal heap separately; see
  [hardware-resources.md](hardware-resources.md).
- Flash is about 79% full. New assets and fonts must earn their bytes.

### Code map

[THEME-NOTES.md](../../THEME-NOTES.md) is the detailed map of every Kaft
change. Read the entry for the area you are changing. In short:

- Theme: `src/components/themes/kaft/`. `KaftTheme.h` holds the design numbers
  (`KaftMetrics`); the other files draw one part each (header, list, library,
  keyboard, option picker, reader menu, frontlight panel, status bar).
- Kaft draws through hooks on `BaseTheme` (`hasRowList`, `hasOptionPicker`,
  `hasKeyboard`, ...). Activities keep input, state and hit rects; the theme
  only draws. Follow this split for new screens.
- Icons: export the SVG from Figma into `assets/kaft/icons/`, add it to `ICONS` in
  `scripts/make_icon_font.py` and run it; draw it with `drawIconArt`. The titles of the
  boot, sleep and crash screens are in there too. Do not hand-edit the generated headers.
- Sizes: draw in design px (`designToLogical`), never in panel px, or the Scale setting does not
  reach it. Book pages are the exception (`GfxRenderer::BookScope`).
- Strings: every user-facing string uses `tr(STR_*)`. Add keys to
  `lib/I18n/translations/english.yaml` and regenerate; see the
  [translation workflow](generated-files-cache.md#translation-workflow).
- Fonts: `src/SdCardFontSystem.cpp` loads Allo and card fonts through
  FreeType (`lib/EpdFont/TtfEpdFont.cpp`).
- FreeInk SDK: the `freeink-sdk` submodule points at a Kaft fork of the SDK.
  SDK changes go to that fork first, then the submodule pointer is committed
  here. A fork of Kaft needs its own SDK fork to change SDK code.
- Version: Kaft's own number is `[kaft] version` in `platformio.ini`;
  `[crosspoint] version` stays the upstream number.

### How to verify

- Build: `pio run -e metalio_eink4_plus` (needs PlatformIO 6.2+ on Python
  3.13).
- Desktop preview:
  `pio run -e simulator_metalio_eink4_plus -t run_simulator`. It shows layout
  and gray frames (an even 16-level ramp), but not refresh speed or touch
  feel.
- Flash a connected device: `pio run -e metalio_eink4_plus -t upload`. Only
  flash when the human asks you to.
- Hardware testing is the human's job. A build that compiles is not a
  finished change. Tell the human what to check on the device.
- Firmware changes still go through the
  [firmware handoff](../skills/firmware-handoff/SKILL.md).

### Staying mergeable with CrossPoint

Kaft takes in CrossPoint changes from time to time
(see "Pull updates from the main project" in `THEME-NOTES.md`). Keep that
cheap:

- Put Kaft code in Kaft files (`themes/kaft/`, theme hooks) instead of
  editing shared CrossPoint files where you can.
- When shared code must change, keep the change small and behind a theme hook
  or `UITheme::isKaft()`, so other themes and boards behave as before.
- Do not reformat or reorganize CrossPoint files you are not changing.
- Fixes that help every CrossPoint user belong upstream; mention them to the
  human.

### Keep the docs current

- `README.md` is the public front page. Update it in the same change when the
  design choices, supported devices, install steps, versions or build steps
  change.
- `THEME-NOTES.md` records how each Kaft change works and where it lives. Add
  or update its entry with every Kaft change.
- Write in plain English for non-native readers. No marketing.
