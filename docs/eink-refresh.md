# Drawing on e-ink: what we learned

Read this before you change how a frame reaches the panel, when a full refresh
happens, or how a screen reacts to a tap. It comes from a study of other e-ink
software and of our own drivers (December 2026). Each fact says where it comes
from. "Read in code" is not the same as "seen on a reader".

## Rules

1. **Drive only what changes.** A pixel that keeps its tone gets no drive, also
   when it is gray. A whole-screen effect for a small change is a bug.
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
6. **A key press answers first and is perfect later.** Leave the few pixels
   that make the frame long for a later frame (`quickNextFrame()`).
7. **Grays stay.** No fix may trade a gray for black and white or for dots,
   unless the designer chose that.
8. **Say what was measured.** The simulator shows how much a frame changes and
   host tests show the drive of each pixel. Only a person with the reader can
   judge ghosts, tones and speed.

## What each reader does now

**X4 Pro with the UC8179 controller** (`displayGray4Frame`, `Uc8179Driver`)

| Pass | When | Looks like |
| --- | --- | --- |
| Held | Up to 60% of the pixels change | Only changed pixels move |
| Direct | More than that, unknown content, a scroll step, or 200% added up and this change is 10% or more | One full flash, about 1.2 s (log) |

- The tones on the glass are kept in the driver (four planes in PSRAM).
  `grayChangePercent()` compares a new frame with them. It also knows a book
  page and a black and white frame, so a menu can open over a page without a flash.
- A Held frame has two waveforms: one to white or black (25 frames), one that
  lifts changed grays (6 frames). It uses the doses of the older overlay path,
  so a tone is the same whichever way it was drawn (host test in `test_pro.cpp`).
- X4 Pro batches with the UC8279 still use the older overlay path and count
  lines (`smallGray4Change`). They need the same change.

**Metalio E-Ink 4 Plus** (`EpdiyDriver`, `my_waveform_tuned_set`)

- The gray table has two stages. Everything that starts or ends white, or ends
  black, is done in the first. Only gray to another gray needs the second, and a
  handful of such pixels (soft edges) doubled every frame.
- A quick frame leaves those pixels for later. With the real table and simulator
  frames of typing, a key press takes 13 to 14 phases instead of 26 to 27. At
  about 20 ms per phase that is about 0.27 s instead of 0.54 s (calculated).
- More than 1/256 of the panel waiting: the frame is an ordinary one.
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

- Quick frames for menus on the Plus. Menu frames in the simulator would also
  drop from 25 to 27 phases to 14 to 16, but more soft edges would wait.
- A per-pixel engine on the Plus, so a second key can start before the first ends.

## How to check a change

1. X4 Pro drive per pixel: `python3 freeink-sdk/libs/display/FreeInkDisplay/test/host/run_pro.py`
   (`testUc8179HeldGray`).
2. Plus frame choice: `run_epdiy_policy.py` in the same folder.
3. Plus frame time on the reader: the serial line `tuned quick frame: ... ms`.
   Do not open the serial port unasked, it restarts the Plus.
4. On the reader: type a word, open and close the reading menu, walk through
   Settings, and look for blinks, ghosts under grays and uneven edges.
