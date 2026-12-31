# Drawing on e-ink: what we learned

Read this before you change how a frame reaches the panel, when a full refresh
happens, or how a screen reacts to a tap. It comes from a study of other e-ink
software and of our own drivers (December 2026). Each fact says where it comes
from. "Read in code" is not the same as "seen on a reader".

## Rules

1. **Drive only what changes.** A pixel that keeps its tone gets no drive, also
   when it is gray. A whole-screen effect for a small change is a bug. The small
   top-ups for resting white and black on the Plus are deliberate.
   They push one way with nothing back, so give them at most once per change:
   uneven drive ages a panel (E Ink patent US 8,558,783).
2. **Measure a change by area, not by lines.** Panel lines run from top to
   bottom in portrait, so one wide, low change touches every line. Opening
   Settings changes 13% of the pixels and 100% of the lines.
3. **A clean flash is a cleaning tool, not the way to show a screen.** Use one
   when most of the screen changes, when the panel's content is not known, or
   when enough small changes have added up. Never while someone types.
4. **Never reach a new gray by blinking the old ones.** Grays are made by going
   to black first and then lighter. That is fine for a pixel that changes and
   wrong for one that does not.
5. **Do not shorten a waveform phase to save time.** The length of a phase
   decides the gray. Use fewer phases of the same length instead.
6. **Only a key press may be finished later.** It may leave the few pixels that
   make the frame long for a later frame (`quickNextFrame()`). A menu or a screen is
   complete in its first frame, even if that takes longer.
7. **Grays stay.** No fix may trade a gray for black and white or for dots,
   unless the designer chose that.
8. **Know what the framebuffer hides.** A book page's soft edges are gray on the
   glass but black in the frame of a menu over it. Treating the two as equal
   leaves faint letter outlines in black areas, or makes text heavier each time
   a menu closes.
9. **Say what was measured.** The simulator shows how much a frame changes and
   host tests show the drive of each pixel. Only a person with the reader can
   judge ghosts, tones and speed.

The clock in the header asks for one ordinary frame a minute on the Plus and X4 Pro (`statusline::clockBehind()`),
until the reader sleeps. On the Plus that frame also gives resting black and white their usual top-up. Not measured on a
reader yet.

## What each reader does now

**X4 Pro with a UC8179 or UC8279 controller** (`displayGray4Frame`, `Uc8179Driver`,
`Uc8279X4Driver`). On the UC8279, Held passes have not been tried on a reader yet.

| Pass | When | Looks like |
| --- | --- | --- |
| Held | Up to 60% of the pixels change | Only changed pixels move |
| Clean, then Held | The first gray frame after a start or sleep, when the tones on the glass are not known (not after a silent reboot) | One full black and white refresh, then the grays |
| Direct | More than that, unknown content, a scroll step, a requested clean refresh, or 200% added up since the last clean one and this change is 10% or more | One full flash, about 1.2 s (log, UC8179) |

- The tones on the glass are kept in the driver (PSRAM).
  `grayChangePercent()` compares a new frame with them. It also knows a book
  page and a black and white frame, so a menu can open over a page without a flash.
- A Held frame has two waveforms: one to white or black (25 frames), one that
  lifts changed grays (7 frames, 6 on some UC8279 panels). When solid parts go from one ink tone
  to another (gray to black, black to gray), the first waveform is 36 frames and wipes it: 18
  to white, 18 to black. Before 1.2.0 was released it got 4 frames to black, and old text stayed
  readable in black buttons and gray keyboards (seen on the reader). Soft edges
  alone still get those 4, so a key press takes no longer. All key labels at once may. A gray gets the same drive as on the older
  overlay path (host test, from white), but on the UC8179 both get one frame more to white: 3 for
  light gray and 2 for dark gray, the owner's picks on the reader (29 December 2026). With 1 the dark
  gray was too dark. Separators looked best with 3, so they are light gray. A Direct frame ends with
  4 and 2, so its light gray may be a little lighter. Page text, sleep covers and the sleep clock do
  not use this pass.
  Library covers do, and their dots still count on the old, slightly darker grays.
- When a gray area turns into the dots of a dimmed page (the control panel opens over the reader
  menu), the first waveform is 50 frames: 25 to white, then 25 to black. With both at once, dots next
  to paper that was still being whitened came out lighter, and the menu's tiles stayed visible in the
  dimmed page (seen on the reader; the cause is read from the code, not measured, and the fix is not
  seen on a reader yet). It takes about one tile of new dots; the driver knows them by the grid that
  `GfxRenderer::veilDots` draws.
  A dithered picture over old ink uses the same waveform, for example a cover when a menu closes:
  the menu's text stayed visible in the cover (seen on the X4 Pro in 1.2.3-rc.6; the cause is read
  from the code, the fix is not seen on a reader yet). By calculation it takes
  14 frames (about 0.25 s) longer than before. Going from one cover to another can take it too; text
  keeps the shorter waveform. `X4ProHeldGray::changes` knows a dither by its repeat every 4 pixels.
- A page's soft edges stay as they are while nothing right beside them changes,
  and are drawn fully where something new covers them. When the page returns, what
  stayed is held (`X4ProTextAa::recordFrame`).
- A Direct frame drives a light gray only 8 frames to white before it goes to black, too few
  to wipe a black sleep digit under it (read in code, fits a photo). That is why the first
  frame after sleep is not a Direct one. Other Direct frames can leave such a trace too.
- Known: after a text setting changes in an open sheet, closing the sheet can leave
  the page's edges a little dark until the next page. To be judged on the reader.
- Scrolling flashes once per step on purpose: the owner tried it and kept it.
- On the UC8279 a Held pass gives light and dark gray the same drive, as the overlay
  path does there. After a change the two may look the same, and different from grays
  drawn by Direct. Judge this on the reader.
- A book page is one waveform with four tables: black, white, hold, and one gray for the edges
  of letters (5 frames to black, 1 to white). That gray was also used for the light part of
  the progress bar, and each page turn drove it again. From gray, that ends near the dark gray,
  so the bar was darker than in the Library (seen on the reader; the cause is read in code).
  Now the UC8179 has a flat gray for areas (`OverlayGray::Flat`): made as black with the page, then
  lifted by a second pass with the 3 frames that menus use, and not driven while it stays.
  The second pass (7 frames) runs when some of it is new, and on every fourth page, where it
  also gives resting white its 2 frames. Pages with images and the UC8279 still use the edge gray.
- Both drivers share `X4ProHeldGray.h`: the tones on the glass and what to drive.
- Counting lines (`smallGray4Change`) is only used when the memory for Held could not
  be allocated. An X4 Pro with an SSD1677 panel has neither Direct nor Held and always takes the overlay path.

**Seeed Sticky with an SSD1677 or SSD2677 controller** (`displayGray4Frame`, `Ssd1677Driver`,
`Ssd2677Driver`). Never seen on a reader: everything here comes from the code and host tests.

- Two passes, no Direct: Held as on the X4 Pro, and where the X4 Pro takes a Direct frame,
  a full black and white refresh followed by a Held pass that adds the grays. Scroll steps are Held too.
- Held reuses drive that the Sticky already runs: to black and to white as on a book page, then
  the lift from the soft edges of letters. On the SSD1677 that is 17 frames to black, 24 to white, and 9 (light) or
  6 (dark) back from black. On the SSD2677 it is 24, 24, and 4 or 3.
- Solid parts that go from one ink tone to another are wiped first, and soft edges alone get 4 frames to
  black, as on the X4 Pro.
- A black and white frame after grays starts each gray opposite its target, so none stays behind.
- Without PSRAM for the shown tones it takes the overlay path.
- Those lifts were made for thin edges. If large areas look uneven, or light and dark too
  close together, start with the lift tables (`lut_grayscale_sticky`, `lut_picco_se0400_gray`). Other
  passes and boards share them, so make a copy to tune.
- The pressed state of a touch waits 400 ms, as on the X4 Pro (was 90 ms).

**Metalio E-Ink 4 and BOOX Picco** (same drivers as the Sticky). Never seen on a reader.

- Everything above for the Sticky holds, with each panel's own text and lift tables. The E-Ink 4 has
  an SSD1677. A Picco has one of four panels, found at start: YRD0426, DEPG0397 or OPM040B3 (SSD1677), or
  SE0400NQW47 (SSD2677).
- YRD0426 and OPM040B3 take the Sticky's text and lift tables: their stock gray table does not
  drive dark gray.
- YRD0426 and OPM040B3 draw a page's soft edges in a pass of their own. `X4ProHeldGray::showsOverlay` takes
  that page as known, so a menu over it does not flash.
- A clean frame on the E-Ink 4 goes to black first. Grays count as white in its old plane, or
  they would not be driven to black.

**EEGO A4** (`Uc8279cA4Driver`). Never seen on a reader.

- Overlay path with both grays (`setOverlayFullTone`), the pass that draws pages with pictures. The
  grays are made as black with the ink, and a short second refresh lifts the light ones.
- No Direct frames: the driver has them, but each flashes the whole screen twice.
- Outside the reader the driver holds black that stays black, and skips a refresh that drives
  nothing. A book page still drives all its black.
- A menu over a black and white screen starts from that screen, not with a clean refresh.

**M5 Paper Mono** (`PaperMonoDriver`). Never seen on a reader.

- One gray between black and white. Light gray is drawn in it and dark gray in black, so
  secondary text is black, and a disabled tile looks like one that is on. Pictures are dithered between the
  three tones; that the gray is halfway is an estimate.
- Overlay path. In a fast frame outside the reader only pixels that change are driven. A book page still drives all its ink.
- The first clean frame after a start is black and white, then the gray is added.

**Going back to dot patterns** on one reader: add `-DCROSSPOINT_GRAY_UI=0` and `-DFREEINK_HELD_GRAY=0`
to its three environments in `platformio.ini`. The second frees the 240 KB that the SDK keeps for the
shown tones (Sticky, Picco and E-Ink 4). The 400 ms wait goes back to 90 ms with it. Pictures
and sleep screens never used the new passes of the EEGO A4 and the Paper Mono, so nothing else changes.

**Metalio E-Ink 4 Plus** (`EpdiyDriver`, `my_waveform_tuned_set`)

- The gray table has two stages. Everything that starts or ends white, or ends
  black, is done in the first. Only a change to a gray from another gray, or from
  black to some grays, needs the second. A handful of such pixels (soft edges)
  doubled every frame.
- A quick frame leaves those pixels for later. With the real table and simulator
  frames, a key press takes 13 to 14 phases instead of 26 to 27. At about
  20 ms per phase that is about 0.27 s instead of 0.54 s (calculated). Measured on a
  Plus: 0.27 to 0.32 s, and 0.55 s for one ordinary frame that also powered the panel up.
- Only the keyboard shows quick frames, for a key pressed or released while the keys keep
  their labels. It uses `displayBufferAsync()` for them. `displayBuffer()` always draws a
  complete frame.
- 2 s after the last quick frame, `settleSoftEdges()` shows the same image again. Only
  the waiting pixels change tone. Resting white and black get no top-up here, because
  the quick frame gave one. That holds for any ordinary frame right after a quick one
  that left pixels waiting.
  `ActivityManager::loop()` asks for it.
- More than 1/64 of the panel waiting: the frame is an ordinary one.
- A key press can join the one still being drawn (`joinGray16Image()`, `EpdiyJoin.h` in
  the SDK). While a quick frame is drawn, every pixel has a code with its own list of
  steps. A pixel at rest starts its change at the next phase. A pixel that is moving
  first finishes, so its gray stays right. The key waits for a frame of its own when
  the running one is not quick, when no code is free (256), when the frame could get
  longer than 96 phases, or when more than 1/64 of the panel would keep an old tone.
  In the simulator a key needed 2 to 26 new codes (calculated, December 2026).
- These frames are shown without waiting, so the next tap is read and drawn meanwhile. Other screens
  still wait for their frame, and so does the keyboard in night mode.
- If the panel's data stream fails after a key has joined, the screen is cleared and
  drawn again, with a flash.
- Never draw while the reader's own flash is being written, as a firmware update does. Seen on
  the reader (December 2026, update to 1.2.1): text repeated every 16 lines at the left edge, a
  negative of the last good image, and ghosts afterwards. Likely cause (from a photo and the
  code, not measured): the CPU feeds this panel line by line, and a flash write stalls it. The
  panel then gets the last two 8-line buffers again and again, and the frame stops halfway,
  where a full redraw looks like a negative. The update now waits for each progress frame
  (`UPDATE_PROGRESS_INTERVAL_MS`).
- A clean frame (the page refresh set in Settings, the refresh button, a switch to inverted
  colors) flashes the old image to black and white, then draws the new one from white. The flash
  drives every pixel alike, so old ink stays a little darker (measured in the SDK docs). When the
  driver knows what was on the glass, old ink that turns white therefore also gets its usual clearing
  frames. That adds no phases, and the drive is more even: black takes 10 pushes, and clearing it now
  gives 11 back instead of 2 (`kGrayUiLevels`, read in code). Not seen on a reader yet.
- The first frame after a start clears the glass, whatever it holds. The boot screen was black and white up to
  1.2.6, so the frame after it began with a clear cycle too (`g_builtinInk`). In grays the boot screen has that
  cycle itself and the next fast frame is an ordinary one: one flash less when the Library appears (read in code,
  not seen on a reader yet). If the logo shows through there, set `cleanInitialHome` in `main.cpp` for the Plus.
- The framebuffer has no grays. Shown again outside a gray frame, it turns the whole screen
  black and white, as the refresh button did up to 1.2.2 on every screen but a book page. Begin a
  gray frame first when `grayLevelsCurrent()` is true.
- The panel's power takes about 85 ms to come up. It stays on 1 s after a frame
  and 3 s after a quick one, because pauses while typing are longer than 1 s.

## How others do it

- [Glider](https://github.com/Modos-Labs/Glider) treats each pixel as its own
  update, answers in fast black and white, and redraws in gray once the image is
  still.
- [KOReader](https://github.com/koreader/koreader) refreshes only the pressed key
  in its fastest mode, then the text field, and flashes only now and then.
- [ESPHome PR 18470](https://github.com/esphome/esphome/pull/18470) keeps grays
  outside the change on the UC8179 with waveforms that do nothing for unchanged pixels.
- [M5GFX](https://github.com/m5stack/M5GFX) counts waveform steps per pixel, so
  updates can overlap, and has separate tables for quality, text and speed.
- [UC8179 datasheet](https://www.orientdisplay.com/wp-content/uploads/2022/09/UC8179.pdf):
  layout of the waveform tables.

## Tried or turned down, do not repeat without a new reason

- A clean frame when Reading and Unread or Finished trade places on the Plus: too heavy a flash, and
  some of the old list stayed (owner, on the reader, 31 December 2026).
- Redrawing all text when a menu closes: even text, but too intense a flash.
- A one-pass X4 Pro waveform without dark gray: turned down on its look.
- The black and white fast mode (DU) for gray changes on the Plus: light grays
  went missing, ghosts and darker patches stayed.
- Quick frames for menus and screens on the Plus: 0.2 to 0.3 s faster, but old text and
  edges showed until the second frame. The owner, on the reader, 29 December 2026: "it all looks
  really bad before the second pass".
- Scanning only a window of the Plus for tuned grays: shorter phases, other grays.

## Ideas not built

- Overlapping frames for menus on the Plus, as the keyboard has. Those screens now count
  on a finished frame when `displayBuffer()` returns.

## How to check a change

1. X4 Pro drive per pixel: `python3 freeink-sdk/libs/display/FreeInkDisplay/test/host/run_pro.py`
   (`testUc8179HeldGray`, `testUc8279HeldGray`). Sticky, Picco and
   E-Ink 4: `run_picco.py` (`testHeldGray`). EEGO A4: `run_uc8279c_a4.py`. Paper Mono: `run_papermono.py`.
2. Plus frame choice: `run_epdiy_policy.py` in the same folder. Overlapping key
   presses: `run_epdiy_join.py` checks the drive of every pixel.
3. Plus frame time on the reader: the serial line `tuned quick frame: ... ms`
   (`tuned hold` for the edges drawn later and for a menu over a page).
   `quick frame joined` is a key that did not have to wait. The frame time that follows
   then covers all joined keys; `joinable pass: ... phases` says how long the drive was.
   Do not open the serial port unasked, it restarts the Plus.
4. On the reader: type a word, open and close the reading menu, walk through
   Settings, and look for blinks, ghosts under grays and uneven edges.
