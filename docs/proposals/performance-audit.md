# Where Kaft can be faster, and ask less of the screen

Date: 2026-12-10. Device: Metalio E-Ink 4 Plus (`metalio_eink4_plus`).
Based on `claude/test-0.2.x` (839f3ccf). This is a report only. No firmware
code was changed.

**Since then:** findings 1 to 6 and a small part of 10 (the control panel veil)
are implemented on this branch for a device test. The findings below describe
the code as it was before.

**How sure is this?** Everything below comes from reading the code. Nothing
was measured on the device. Times are estimates from the screen's own recipe
tables, at about 20 ms per screen step (`docs/gray16-tuning.md`). The last
section says what to record on the device to get real numbers.

## In short

The screen is usually the slowest part. One change takes about half a second.
A "clean" change, where the whole screen goes black and then white, takes about
a second. So the best wins are the places where Kaft changes the screen twice,
or flashes it when it does not need to.

Ranked by how much you would notice:

| # | What you notice now | What it would be | Gain | Work |
|---|---|---|---|---|
| 1 | Quick resume sleep adds the moon, then redraws the whole screen anyway | Only the moon appears | 1 flash, about 1 s, every sleep | Small |
| 2 | Tapping a choice in a sheet refreshes twice: highlight, then result | Once | about 0.5 s per tap | Small |
| 3 | Letting go of the brightness or warmth slider flashes the whole screen | No flash | 1 flash, about 1 s | Small |
| 4 | A page with a picture refreshes two or three times, and the page after it flashes | One refresh | about 0.7 to 1.5 s per picture page | Medium |
| 5 | Waking the device includes half a second of plain waiting | Gone | 0.25 to 0.55 s, every wake | Small |
| 6 | Opening a book and going back to the Library both flash | A normal change | about 0.5 s and 1 flash, each way | Small, needs your eyes |
| 7 | New covers make you wait, with a screen refresh for each one | Library appears at once; covers fill in | seconds to tens of seconds | Medium |
| 8 | Unread, Finished and search get slower as the library grows | Instant | up to seconds on big libraries | Small |
| 9 | The Home button waits a third of a second to see if you tap twice | Instant | 0.35 s, every press | Tiny, your call |
| 10 | Light gray areas go almost black before they turn light | Calmer sheets | less flashing | Design choice plus tuning |

**Suggested order:** 1, 3, 2, 5 (four small, safe changes in one batch),
then 9 and 6 (you decide after trying them), then 8, 7, 4. Leave 10 for a
gray tuning session.

### Decisions for you

- **Home button (9):** keep double-tap for the front light and the short
  delay, or drop double-tap and make Home instant? The light is also in the
  control panel.
- **Flashes on open and close (6):** they hide leftover shadows ("ghosting").
  Try a build without them and say whether you see shadows.
- **Dimmed backgrounds (10):** the dimming behind a sheet costs a dark flash.
  Would you accept a grainier dim, a stronger one, or none in the control
  panel?

## How the screen works (needed for the details)

- Every UI screen and every text page with anti-aliasing is a 16-gray image.
  It is drawn with Kaft's own recipe table: 27 steps at most
  (`my_waveform.c:208-271`, table `kGrayUiLevels` in
  `lib/GfxRenderer/GfxRenderer.cpp:805`). Steps that move no pixel at the start
  or end are skipped, so a pure black and white change is shorter.
- The panel is always driven as a whole. There is no small-area update. A
  frame that is identical to the one on screen is skipped
  (`EpdiyDriver.cpp`, `displayGray16Image`, "already on the glass").
- `HALF_REFRESH` and `FULL_REFRESH` mean a clean frame. For a gray frame that
  is `TunedClean`: 10 steps black, 10 steps white, 3 rest
  (`epdiy/src/render.c:450-474`), then the image. About 1 s with a black flash.
- Black and white frames use the maker's table: 36 steps when "fast", 48 when
  "all pixels".
- The first gray frame after a black and white frame **always** runs the clean
  cycle, even if it asked for a fast one (`g_builtinInk` in
  `EpdiyDriver.cpp`, `displayGray16Image`).
- The screen's power takes about 85 ms to come up and stays up 1 s after a
  frame (`EpdiyDriver.cpp`, `kPowerHoldUs`).

| Frame | Steps | Estimated time |
|---|---|---|
| Gray UI, fast | up to 27 | about 0.55 s (a tester video showed about 0.4 s) |
| Black and white, fast | 36 | about 0.7 s |
| Black and white, every pixel | 48 | about 1 s |
| Gray, clean | 23 + up to 27 | about 1 s |

SDK line numbers are from submodule commit `2b6d799`.

---

## Findings in detail

Each one: where, why, change, gain, risk, how to check on the device.
"4-gray" marks findings that also matter for the X4 Pro branch.

### 1. Quick resume sleep still redraws everything (this week's fix is half done)

- **Where:** `EpdiyDriver::deepSleep` (SDK, `EpdiyDriver.cpp`):
  `if (g_started && g_glassMatchesFront && !g_deepInk) drawFront(Draw::Gc16All);`
  Called from `enterDeepSleep` (`src/main.cpp:650`).
- **Why:** commit 31dd4dd5 makes `renderLastScreenSleepScreen` add the moon as
  a fast gray frame (`SleepActivity.cpp:1150-1180`). A fast gray frame does not
  set `g_deepInk`, so `display.deepSleep()` then drives every pixel again with
  the maker's table. That is a full flash. The buffer also holds levels meant
  for Kaft's table, so grays can come out a different shade under the maker's
  table.
- **Change:** in the SDK, skip that redraw when the last frame was a
  calibrated one that only changed some pixels, or let Quick resume ask to
  skip it.
- **Gain:** one flash and about 1 s on every Quick resume sleep.
- **Risk:** low to medium. The redraw exists to leave a solid image on an
  unpowered panel. Check after some hours asleep that grays have not faded.
- **Check:** Quick resume on, press power on the Library. Only the moon may
  change. Leave it overnight and look again. The serial log should show no
  "GC16 all" frame after the moon.

### 2. Option sheets refresh on touch down and again on release (4-gray)

- **Where:** `src/components/OptionPopup.h:125-135` sets `selectedIndex`,
  `pressShown = true` and calls `requestUpdate()` on touch down. Release
  redraws again (`:104-110`). The highlight is visible
  (`:379`, `spec.cursor = ... || pressShown`).
- **Why:** lists already avoid this on purpose
  (`UiListActivity.cpp:157-162`: "it costs a second e-ink refresh per tap").
- **Change:** drop the touch-down redraw for touch. The result frame can still
  show the pressed row.
- **Gain:** one refresh (about 0.5 s) per tap in every option sheet.
- **Risk:** low. The haptic tick still confirms the tap.
- **Check:** open any option sheet, tap a row: one change.

### 3. The light slider ends with a full flash

- **Where:** `src/activities/util/FrontlightPanelActivity.cpp:297-302`:
  when a drag ends, `cleanRefreshPending = true`, so `render` uses
  `HALF_REFRESH` (`:548`).
- **Why:** meant to clean ghosts left by the drag. With gray frames it is the
  full black and white clean cycle.
- **Change:** use a fast refresh when the drag ends. Keep the clean refresh for
  Invert colors.
- **Gain:** one flash and about 1 s after each slider drag.
- **Risk:** low. Possible faint trail inside the slider bar; check it.
- **Check:** drag brightness and warmth several times. No flash, no trail.

### 4. Picture pages refresh two or three times (4-gray, check there)

- **Where:** `EpubReaderActivity.cpp:2374-2389` sends only pages **without**
  images as one gray frame. Image pages take the older path:
  1. if the image is not decoded yet, a placeholder refresh (`:2391-2396`);
  2. a black and white refresh (`:2413-2418`);
  3. a gray overlay refresh (`displayGrayBuffer`).
  `combinedGrayscaleBase` (`:2355`) excludes image pages on this board, although
  the driver can draw base and grays in one pass
  (`EpdiyDriver.h`, `GrayscaleBase::Combined`).
- **Why it also hurts the next page:** `pagesUntilFullRefresh = 1` (`:2418`)
  forces a clean refresh, and the black and white frames force one anyway (see
  "How the screen works"). Two picture pages in a row each get the 48-step
  clean base.
- **Change:** first step: let image pages combine base and grays on this board
  (one condition). Better: draw image pages as one 16-gray frame like text
  pages, which also gives pictures more grays. Then drop the forced clean
  refresh after them.
- **Gain:** about 0.7 s per picture page, about 1 s and a flash on the page
  after. Large for comics and illustrated books.
- **Risk:** medium. Picture quality and ghosting must be judged on the glass.
- **Check:** a book with full-page pictures: turn into, through and out of them.

**Related:** the same "black and white frame, then gray frame" rule means that
with text anti-aliasing **off**, and in XTC books, opening the reader menu or
control panel flashes the whole screen black each time. Sending those pages as
gray frames too would remove it.

### 5. Half a second of waiting at every wake (4-gray: the first item)

The Plus sleeps powered off, so every wake is a full start.

- `src/main.cpp:733-736`: `delay(250)` because of
  `CROSSPOINT_WAIT_FOR_USB_SERIAL` (`platformio.ini:540`). The comment says
  release builds should not pay this; the Plus build sets the flag.
  The X4 Pro environment sets it too.
- SDK `MetalioEInk4PlusBoard.h:144`: `delay(300)` for the touch chip, with
  nothing else running meanwhile.
- **Change:** remove the flag from release builds. Note the time of the touch
  reset and wait only for what is left when touch is first used.
- **Gain:** 0.25 s, plus up to 0.3 s.
- **Risk:** the flag: early serial lines can be lost while developing. The
  touch wait: medium, a touch chip read too early may fail; keep the full 300 ms
  from reset to first read.
- **Check:** sleep, wake, tap at once. Touch works every time over ten tries.

### 6. Clean flashes on opening and leaving a book

- **Where:** `ReaderActivity.h:17`: `pagesUntilFullRefresh = 0`, so the first
  page of every opened book is a `HALF_REFRESH`
  (`ReaderUtils.h:219`). Leaving: `ActivityManager.cpp:413-427` forces a clean
  Library on this board. Every 15 pages also gets one
  (`CrossPointSettings.h:350`).
- **Why:** written for black and white frames, which leave shadows. Text pages
  and the Library are now both gray frames, and Kaft's table clears every
  changed pixel to white first.
- **Change:** try fast refresh on open and on return when the page was a gray
  frame (keep clean after picture pages). Try 30 pages for the periodic one.
- **Gain:** about 0.5 s and one flash each time.
- **Risk:** ghosting. Only a person can judge this.
- **Check:** open and close five books; read 40 pages. Look for shadows of the
  old screen in white areas.

### 7. Covers block the Library, and each is decoded twice (4-gray)

- **Blocking:** `LibraryListActivity.cpp:154` calls `makeShelfCovers()` inside
  `onEnter`, before anything is drawn. For each missing cover it also calls
  `statusline::show` (`:1553-1558`), which is its own screen refresh. Ten books
  add about 5 s of refreshes on top of the work. List covers already do this the
  good way: one per quiet moment (`:190-200`, `:1188-1216`).
- **Decoded twice:** `lib/Epub/Epub.cpp:1111-1119` (JPEG) and the PNG branch
  below decode the picture once for the 1-bit thumbnail, then `seek(0)` and
  decode again for the gray copy.
- **Also:** shelf and list use two sizes, so one book's cover can be unpacked
  from the EPUB and decoded four times.
- **Change:** (a) make shelf covers in quiet moments, with the placeholder until
  then, and one redraw at the end; (b) decode once, make the 1-bit copy from the
  gray one; (c) later, make both sizes in the same pass.
- **Gain:** (a) the Library appears at once; (b) roughly halves cover time (an
  earlier note puts it at 2 to 8 s per book).
- **Risk:** (a) low, the pattern exists. (b) medium: the 1-bit result must look
  the same.
- **Check:** delete `/.crosspoint` covers (Settings, Clear cache), open the
  Library. It should be usable at once. Serial: "Generated thumb BMP" times.

### 8. The library index is read from the card in tiny pieces (4-gray)

- **Where:** `lib/LibraryIndex/LibraryIndexFile.cpp:51-61`: every lookup is a
  seek and a read.
  - Switching to Unread or Finished reads every book
    (`LibraryListActivity.cpp:745-800`), and for each one `readPath`
    (`LibraryIndexFile.cpp:234-262`) walks the folder list from the start. The
    comment there says this is never done while paging; Kaft's shelves do.
  - Search does the same for every book.
  - Drawing a list page takes about 8 reads per row (`rowTextFor`,
    `LibraryListActivity.cpp:837-862`).
- **Change:** read the whole index file into PSRAM when it opens (at most a few
  hundred KB of 16 MB) and serve `readAt` from memory. One small change, all
  three get faster.
- **Gain:** probably tens of ms with 20 books; seconds with hundreds of books in
  many folders.
- **Risk:** low. Fall back to reading the card if the memory is not there.
- **Check:** a card with 200+ books: switch Reading, Unread, Finished; search.

### 9. Home button waits for a possible second tap (4-gray if the board has it)

- **Where:** `src/util/HomeButtonInput.h:25` (`DOUBLE_TAP_MS = 350`), active
  because `homeButtonDoubleTapAction` defaults to the front light
  (`CrossPointSettings.h:319`).
- **Change:** default double tap to nothing (owner's decision).
- **Gain:** 0.35 s on every Home press.
- **Risk:** people who use the double tap lose it unless they set it again.

### 10. Light grays are reached by way of black

- **Where:** `GfxRenderer.cpp:805-811`. Light gray level 1 is 10 steps toward
  black, then 4 back. Level 2 is 8 and 3. Level 3 is only 4 and 2.
- **Where it shows:**
  - The dim behind reader sheets and option sheets
    (`KaftReaderMenu.cpp:184`, `KaftOptionPicker.cpp:121`, 30% = level 5:
    6 steps black). The white of the whole page goes dark and comes back.
  - The control panel dims the rest by only 10%
    (`KaftControlCenter.cpp:228`) = level 2: 8 steps toward black, for a tint
    you can barely see.
  - Light plates: cover placeholders, keyboard background, control panel
    buttons (level 1: nearly full black first).
- **Change (your choice):** drop the 10% veil in the control panel; or use a
  level whose recipe goes less dark; or tune gentler recipes for large areas.
  `docs/gray16-tuning.md` notes the trade: gentle recipes look grainy.
- **Gain:** calmer screen changes. Frames without gray changes also finish
  sooner.
- **Risk:** looks. Needs a tuning session on the glass.

---

## Smaller findings

| # | Finding | Where | Change | Gain | Risk |
|---|---|---|---|---|---|
| 11 | Closing the reader menu re-reads and re-draws the page, because the saved copy is treated as black and white only. It now keeps the grays too | `EpubReaderActivity.cpp:3479-3502`, `GfxRenderer.cpp:3693-3705` | Restore the copy when no text setting changed | faster menu close (page load and draw time; one refresh either way) | Medium: easy to restore a stale page |
| 12 | Font glyphs are thrown away when you leave a book (1 MB of PSRAM freed), so every open starts cold (4-gray) | `ReaderActivity.cpp:112`, `TtfEpdFont.cpp:426-441` | Keep them while memory allows | faster reopen of the same book | Medium: memory with big fonts |
| 13 | The screen powers up (85 ms) after the tap is released | `EpdiyDriver.cpp`, `drawFront` | Power up when a finger first touches | about 85 ms on most taps and page turns | Low; rails stay up a little more often |
| 14 | The Library draws itself twice on entry (the panel skips the second, the work is still done) (4-gray) | `LibraryListActivity.cpp:145` and `:179`: deferred plus immediate update | Keep one | one full draw of CPU time | Low |
| 15 | A status line is painted even for short work, adding a refresh before the work starts | `LibraryListActivity.cpp:164` (library scan), `WifiSelectionActivity.cpp:53-60` | Show only after 1 s, per the Kaft rule | about 0.5 s on short scans | Low |
| 16 | A book that fails to give its details is parsed again on every library scan, and the index is rewritten each time (4-gray) | `LibraryBuilder.cpp:341`, `:352`, `:1249` | Remember the failure | up to 1 s per such book per scan | Low |
| 17 | Deleting a book rescans the whole card (4-gray) | `LibraryListActivity.cpp:509-546` | Remove one entry | seconds on big cards | Medium |
| 18 | Eight UI font faces are built at every start | `SdCardFontSystem.cpp:150-175`, `:1077-1145` | Build the five medium faces when first used | unknown, measure first | Low to medium |
| 19 | The splash draws before loading starts (cold start only; wake has no splash) | `BootActivity.cpp:10-20`, `main.cpp:981` | Load while the splash draws | up to 1 s on cold start | Medium: two things using the screen buffer |
| 20 | Typing: the last pressed key is cleared with its own refresh 0.6 s later | `KeyboardEntryActivity.cpp:964-969` | Clear it with the next change | one refresh per pause | Design choice |

### Already proposed, still not built

`docs/proposals/waiting-states.md` section 5, step 3: scan the library in steps
and show the old list meanwhile. That is still the biggest win for first start
(about 15 s on a tester's device) and after adding books. Item 7a above is its
step 2.

### Bigger ideas, not recommended yet

- **Draw the next page ahead of time** into a second buffer. Worth it only if
  the device log shows page drawing is a large part of a page turn. Glyphs for
  the next five pages are already prepared in quiet moments
  (`EpubReaderActivity.cpp:591-653`).
- **Light sleep instead of power off** for short sleeps: wake would be almost
  instant. It costs battery; needs a power measurement first.
- **Compile the font and picture code for speed** (`-O2` instead of size). Flash
  is 78% full. Measure the gain and the size.

## This week's fixes: are they complete?

| Fix | State |
|---|---|
| Quick resume sleep keeps grays | **Not complete**: finding 1 |
| Brightness double refresh | Steps are fixed; the slider still flashes on release (finding 3). The SDK commit `2b6d799` is not in the main checkout's `freeink-sdk`; it must be fetched and pushed to the SDK fork when merging |
| Reading stack cover cache, gray retry | Complete as far as reading shows. Covers are still made blocking (finding 7) |
| Faster return to Library | Complete. What is left on that path: findings 6, 9, 14 |
| Progress bar no longer re-indexes | Complete |
| Bluetooth icon, warmth % in header | No speed or screen concern found |

## Not about speed, noticed on the way

- Deleting a book from the file browser does not mark the library index as
  changed, so the book stays in the Library until the next scan
  (`FileBrowserActivity.cpp:328`, `BookCacheUtils.cpp:61-67`). Not checked on a
  device.

## Getting real numbers

The current build already logs what is needed. No special build.

1. Plug the Plus into the Mac with USB.
2. In a terminal, in the `crosspoint-theme` folder, run
   `pio device monitor -e metalio_eink4_plus -f time -f log2file`.
   Opening the connection restarts the device; that is expected.
3. On the device, slowly, with a few seconds between steps: wait for the
   Library; swipe the Reading stack twice; open a book; turn five pages; turn
   to a page with a picture and past it; open and close the reader menu; open
   and close the control panel; drag the brightness slider; press Home; switch
   to Unread; sleep with Quick resume; wake.
4. Stop with Ctrl+C. Send the log file.

Lines that answer the open questions:

| Line | Tells us |
|---|---|
| `epdiy_drv ... frame: N ms (power on, waveform) ... skipped=` | real screen time per kind of frame |
| `GFX Time = N ms from clearScreen to displayBuffer` | drawing time per screen |
| `ERS Page render (gray frame): total=` | one page turn, drawing plus screen |
| `MAIN Display initialized`, `MAIN Fonts setup` | where start-up time goes |
| `LIBIDX ... ms`, `shelf cover read` | Library time |
