# Drawing on e-ink: what we learned

Read this before you change how a frame reaches the panel, when a full refresh
happens, or how a screen reacts to a tap. It comes from a study of other e-ink
software and of our own drivers (December 2026). Each fact says where it comes
from. "Read in code" is not the same as "seen on a reader".

## Rules

1. **Drive only what changes.** A pixel that keeps its tone gets no drive, also
   when it is gray. A whole-screen effect for a small change is a bug. The small
   top-ups for resting white and black on the Plus are deliberate.
   They push one way with nothing back, so give them once per change at most:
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
6. **A tap is answered first and made perfect later.** Leave the few pixels
   that make the frame long for a later frame (`quickNextFrame()`).
7. **Grays stay.** No fix may trade a gray for black and white or for dots,
   unless the designer chose that.
8. **Know what the framebuffer hides.** A book page's soft edges are gray on the
   glass but black in the frame of a menu over it. Treating the two as equal
   leaves faint letter outlines in black areas, or makes text heavier each time
   a menu closes.
9. **Say what was measured.** The simulator shows how much a frame changes and
   host tests show the drive of each pixel. Only a person with the reader can
   judge ghosts, tones and speed.

## What each reader does now

**X4 Pro with a UC8179 or UC8279 controller** (`displayGray4Frame`, `Uc8179Driver`,
`Uc8279X4Driver`). On the UC8279, Held passes have not been tried on a reader yet.

| Pass | When | Looks like |
| --- | --- | --- |
| Held | Up to 60% of the pixels change | Only changed pixels move |
| Direct | More than that, unknown content, a scroll step, a requested clean refresh, or 200% added up since the last clean one and this change is 10% or more | One full flash, about 1.2 s (log, UC8179) |

- The tones on the glass are kept in the driver (PSRAM).
  `grayChangePercent()` compares a new frame with them. It also knows a book
  page and a black and white frame, so a menu can open over a page without a flash.
- A Held frame has two waveforms: one to white or black (25 frames), one that
  lifts changed grays (6 frames, 7 on some UC8279 panels). A gray gets the same drive as on the older
  overlay path (host test, from white). Whether it matches a gray drawn by Direct
  has to be judged on the reader.
- A page's soft edges stay as they are while nothing right beside them changes,
  and are drawn fully where something new covers them. When the page returns, what
  stayed is held (`X4ProTextAa::recordFrame`).
- Known: after a text setting changes in an open sheet, closing the sheet can leave
  the page's edges a little dark until the next page. To be judged on the reader.
- Scrolling flashes once per step on purpose: the owner tried it and kept it.
- On the UC8279 a Held pass gives light and dark gray the same drive, as the overlay
  path does there. After a change the two may look the same, and different from grays
  drawn by Direct. Judge this on the reader.
- Both drivers share `X4ProHeldGray.h`: the tones on the glass and what to drive.
- Counting lines (`smallGray4Change`) is only used when the memory for Held could not
  be allocated. An SSD1677 panel has neither Direct nor Held and always takes the overlay path.

**Metalio E-Ink 4 Plus** (`EpdiyDriver`, `my_waveform_tuned_set`)

- The gray table has two stages. Everything that starts or ends white, or ends
  black, is done in the first. Only a change to a gray from another gray, or from
  black to some grays, needs the second. A handful of such pixels (soft edges)
  doubled every frame.
- A quick frame leaves those pixels for later. With the real table and simulator
  frames, a key press takes 13 to 14 phases instead of 26 to 27, and opening or
  closing a menu or a screen 14 to 16 instead of 25 to 27. At about 20 ms per phase
  that is about 0.27 s and 0.32 s instead of 0.54 s (calculated).
- Every fast gray frame is a quick one, except a page turn, so that pages do not
  change again while someone reads on. The first page of a book, or of a chapter that
  had to be prepared, and the page after a menu closes are quick: their edges are drawn 2 s later. The renderer decides this
  in `displayGrayFrame()`, so a screen has nothing to do for it. A frame that nothing
  follows (the last screen kept during sleep) calls `completeNextFrame()` first.
- 2 s after the last quick frame, `settleSoftEdges()` shows the same image again. Only
  the waiting pixels change tone. Resting white gets its usual small top-up here
  and none in the quick frame before it, so it is pushed once per change. Until 29
  December 2026 it was pushed in both. Resting black gets none (except in night mode),
  so text does not get heavier.
  `ActivityManager::loop()` asks for it.
- More than 1/64 of the panel waiting (a list with covers): the frame is an ordinary one.
- A key press can join the one still being drawn (`joinGray16Image()`, `EpdiyJoin.h` in
  the SDK). While a quick frame is drawn, every pixel has a code with its own list of
  steps. A pixel at rest starts its change at the next phase. A pixel that is moving
  first finishes, so its gray stays right. The key waits for a frame of its own when
  the running one is not quick, when no code is free (256), when the frame could get
  longer than 96 phases, or when more than 1/64 of the panel would keep an old tone.
  In the simulator a key needed 2 to 26 new codes (calculated, December 2026).
- Only the keyboard uses this. Its frames are shown without waiting
  (`displayBufferAsync()`), so the next tap is read and drawn meanwhile. Other screens
  still wait for their frame, and so does the keyboard in night mode.
- If the panel's data stream fails after a key has joined, the screen is cleared and
  drawn again, with a flash.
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

- Redrawing all text when a menu closes: even text, but too intense a flash.
- A one-pass X4 Pro waveform without dark gray: turned down on its look.
- The black and white fast mode (DU) for gray changes on the Plus: light grays
  went missing, ghosts and darker patches stayed.
- Scanning only a window of the Plus for tuned grays: shorter phases, other grays.

## Ideas not built

- Overlapping frames for menus on the Plus, as the keyboard has. Those screens now count
  on a finished frame when `displayBuffer()` returns.

## Display lab: tune on the reader

Settings > Display > Display lab, only in the test environments
`metalio_eink4_plus_lab` and `x4pro_lab`. Published builds carry none of it
(`CROSSPOINT_DISPLAY_LAB`, `FREEINK_DISPLAY_LAB`).

- **Knobs** change a frame's drawing at once. Their first values are what a normal
  build does. Table: `lib/hal/DisplayLab.cpp`; read in `GfxRenderer` and, through
  `DisplayLabHooks.h`, in the SDK drivers.
- **Redraw log**: the last 40 redraws. On the Plus the driver reports the real frame
  time. A key that joined a running frame has no time of its own. On the X4 Pro it is
  the time from the start of the redraw until the renderer had waited for it.
- **Save** writes knobs and log to `/display-lab.json`. The knobs are read back at
  every start of a lab build. Normal builds never read the file. To make a value the
  default, change it twice: the constant that normal builds use (in `GfxRenderer.cpp`,
  or the SDK's `kHeldLift`) and the knob's first value in `DisplayLab.cpp`.
- **Playground**: typing, scrolling, grays, gray over text, and overlays.
- "Wipe from black to gray" (Plus) adds or leaves out white pushes where black turns
  into gray 1, 4, 9, 10, 13 or 14, down to one push. Gray 1 normally gets four. Tim's
  photos (29 December 2026) show old black ending lighter than the gray around it, so
  try fewer. "Gray strength" does not change how black turns into these grays, only how
  they are drawn from another tone.
- "Push to white" (Plus) is the top-up that white at rest gets in every frame. It is
  one-way drive without an opposite, so less is better for the panel. Off may leave
  white uneven.
- "Light gray" and "Dark gray" (X4 Pro, UC8179) change calm redraws only, not a flash.

## How to check a change

1. X4 Pro drive per pixel: `python3 freeink-sdk/libs/display/FreeInkDisplay/test/host/run_pro.py`
   (`testUc8179HeldGray`, `testUc8279HeldGray`).
2. Plus frame choice: `run_epdiy_policy.py` in the same folder. Overlapping key
   presses: `run_epdiy_join.py` checks the drive of every pixel.
3. Plus frame time on the reader: the serial line `tuned quick frame: ... ms`
   (`tuned quick hold` for a menu over a page, `tuned hold` for the edges drawn later).
   `quick frame joined` is a key that did not have to wait. The frame time that follows
   then covers all joined keys; `joinable pass: ... phases` says how long the drive was.
   Do not open the serial port unasked, it restarts the Plus.
4. On the reader: type a word, open and close the reading menu, walk through
   Settings, and look for blinks, ghosts under grays and uneven edges.
