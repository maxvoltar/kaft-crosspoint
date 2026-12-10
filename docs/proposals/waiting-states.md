# Waiting and loading in Kaft

Status: step 1 (status line, section 5 #1) built on branch
`claude/status-line-921b46`, waiting for a device test. Steps 2-8 and the
first-start screen (pattern D) are not built.
Date: 2026-12-10

## The problem

When something takes a moment, Kaft draws a black rounded box with white
text ("Loading", "Indexing", "Reading your books...") over the top third of
whatever is on screen. It comes from CrossPoint and was never designed for
Kaft. It:

- hides the content you were looking at, at the moment you are waiting for it;
- says nothing useful ("Loading" what? how long?);
- costs a refresh to appear, and often forces a slower full refresh on the
  next screen to wipe it away cleanly;
- shows up for one-tap actions that are already finished (bookmark added),
  so the box is mainly a reaction to itself;
- looks the same for a 1 second chapter build and a 15 second first start.

About 35 places in the code draw it. Kaft already has four better habits
in some screens, which this proposal grows into the rule:

- **List covers**: a gray placeholder with a small clock while the cover is
  made, filled in later with one redraw. The list never waits.
- **Page count**: the status bar shows "…/…" while the book's page count is
  worked out, then the real number.
- **Bluetooth**: "Connecting Bluetooth…" appears in place of the status bar
  title, not over the page.
- **Settings flow screens** (clock sync, firmware update, clear cache): a
  designed screen with a heading, one line of text and a progress bar.

## 1. Principles

1. **Keep the content, mark only what is missing.** If the screen can be
   drawn with some parts unfinished, draw it and give the unfinished parts a
   quiet placeholder. Never cover finished content to say something else is
   not finished.

2. **Say nothing for a short wait. The line is 1 second.** One e-ink refresh
   takes about a second, and every visible "please wait" costs one refresh to
   show and is wiped by the next one. Below a second the message would arrive
   at the same moment as the result, so it only adds flicker. Above a second,
   people start to wonder whether their tap registered, so they need a sign.
   The reader already uses this rule for chapter builds.
   Two exceptions:
   - when Kaft knows up front the work will be long (a big chapter, a full
     library scan), show the sign at once instead of waiting a second;
   - a tap must always show *something* changed within about a second — at the
     least the pressed row or button state — so the person knows it was heard.

3. **Show how far along, when that is known.** "3 of 12" beats a spinner we
   can't animate anyway. Use a count when the work is a number of things
   (books, covers, fonts); use a bar when it is one long job with a known size
   (a file); use plain words only when neither is known.

4. **One quiet, fixed spot.** Waiting messages live in the status row at the
   top of the screen, where the title or the time sits — never in a box in the
   middle. People learn to glance there, the way they glance at a phone's
   status bar. The spot is small, so updating it is cheap and does not disturb
   the page.

5. **Don't hold the screen hostage.** If the work can carry on while the
   person reads, scrolls a list or opens a menu, let it. Only block taps when
   the result is needed before anything else can happen (opening a book for
   the first time, restarting).

6. **Instant actions confirm on the thing itself.** When an action is done in
   a blink (bookmark, highlight, setting change), the change itself is the
   confirmation: the bookmark corner appears, the row updates. No message.

7. **One visual language.** The same five patterns below cover every case.
   Same type, same grays, same words for the same situation everywhere.

8. **Words say what is happening to *your* things.** "Finding your books",
   "Making covers", "Preparing this chapter" — not "Loading" or "Indexing".
   Sentence case, no ellipsis in the status row (the place already says "in
   progress"), no full stop.

## 2. Patterns

Measurements are in design px on the 342 × 608 frame. Grays are on the
panel's 16 steps, 0 = black, 15 = white; they should map to the existing Figma
variables (primary text, secondary text, placeholder fill) rather than new
ones.

### A. Placeholder in place

For parts of a screen that are not ready: covers, page numbers, counts.

```
 ┌──────────┐   The Name of the Wind
 │          │   Patrick Rothfuss
 │    ◷     │   12%
 │          │
 └──────────┘
```

- The cover box at its final size, filled with the placeholder gray (the
  current cover placeholder fill), with the 18 px clock icon in secondary gray,
  centred. When the real cover exists it replaces the box in the next redraw of
  that screen. That redraw is batched: one redraw when the visible page is
  complete, not one per cover.
- For numbers that are not known yet: "…" in the same type and gray as the
  number would use ("…/…" for page counts, "… books" for a count). No
  shimmer, no gray bar.
- Cost: none extra to show (it is part of the screen's normal draw); one
  partial refresh of the screen when the real content arrives.

Already exists for list covers and the page count. Extend to: shelf covers,
the Library count, About's storage numbers.

### B. Status line (the main replacement for the black pill)

A short line of text in the status row at the very top of the screen, in place
of the screen title or centred between the time and the battery. It is the
same strip that shows "Connecting Bluetooth…" today.

```
 ┌─────────────────────────────────────┐
 │ 9:41    Preparing this chapter   ▮▮ │  ← status row, 24 px tall
 ├─────────────────────────────────────┤
 │                                     │
 │   …the page you were on, or the     │
 │   page you asked for, untouched…    │
 │                                     │
```

- Text: UI 10 (the status row's own size), regular, secondary gray (about
  step 5), so it reads as a quiet note, not an alert.
- Optional count on the right of the text: "Finding your books · 34 of 120".
- No icon, no box, no background change.
- Appears only after 1 second (principle 2). Updated at most once every few
  seconds, and only when the count has changed, so it does not flicker.
- Disappears in the same refresh that shows the result; it never needs its
  own refresh to go away.
- In the reader, while the status bar is hidden, it uses the status bar's
  position at the bottom (or top, per setting) for its single appearance and is
  gone with the next page.
- Cost: one fast partial refresh of a 24 px strip to show (much cheaper and
  calmer than redrawing a box over the page). Zero to remove. The black pill
  costs one fast refresh to show and, in the reader, forces a full (flashing)
  refresh on the next page.

### C. Progress screen

For long work that the person explicitly started and must wait for: firmware
update, clearing the cache, copying files, a full library rescan from
Settings. This is the existing Settings flow screen, unchanged in look.

```
 ┌─────────────────────────────────────┐
 │ ←  Refresh library                  │  header
 │                                     │
 │                                     │
 │          Finding your books         │  heading, bold
 │      This takes about a minute.     │  UI 10, secondary
 │                                     │
 │   ███████████░░░░░░░░░░░░░░░░░░░░   │  bar, 16 px side padding
 │              34 of 120              │  count under the bar
 │                                     │
```

- Use a count ("34 of 120") when the work is countable, a percentage when it
  is a size.
- Bar fill primary (step 0), track placeholder gray. Refresh the bar at most
  every 10% or every 3 seconds, whichever is later — each update is a refresh.
- Ends on a short done state ("120 books found") that leaves on its own after
  2 seconds or with a tap, then returns to where the person came from.

### D. Getting ready (first start and big changes)

A designed full screen used only when there is nothing useful to show yet:
the very first start, and after the card changed a lot (see section 4). A
short checklist, so the person sees that something is moving and how much is
left.

```
 ┌─────────────────────────────────────┐
 │                                     │
 │                                     │
 │                                     │
 │           Getting Kaft ready        │  heading, bold, primary
 │                                     │
 │      ✓  Preparing fonts             │  done: primary, check icon
 │      ●  Finding your books 34 of 120│  now: primary, count in secondary
 │      ○  Making covers               │  next: secondary gray, ring icon
 │                                     │
 │                                     │
 │                                     │
 │            Kaft 0.2.0               │  small, secondary (optional)
 └─────────────────────────────────────┘
```

- Three steps at most. Each row 40 px tall, 16 px icon, 12 px gap, left edges
  aligned, block centred on the screen.
- Only the row that changes is redrawn (partial refresh of one 40 px row), so
  the screen does not flash. Count updates follow the status-line rule (only
  when changed, at most every few seconds).
- The last step ("Making covers") is not waited for: as soon as the books are
  found, Kaft moves on to the Library and makes covers there with pattern A.
  So in practice the person sees ✓ ✓ and then their books. If we decide that
  feels abrupt, the screen can show the third row as ✓ for a moment before
  leaving — open question 3.
- No tap needed to continue. Back/home do nothing during it.

### E. Quiet confirmation

For results that are not visible on the screen by themselves: a failed save,
"No dictionary set", "Highlight saved" when the highlight isn't visible, a
plugin message.

- Shown in the status line spot (pattern B), in primary gray (step 0), for one
  page turn or 3 seconds, then cleared by the next normal refresh — no extra
  refresh to remove it.
- Errors that need action are not toasts: they get the designed error screen or
  a sheet with what to do.
- When the action changes something visible, use no confirmation at all
  (principle 6). Example: adding a bookmark already draws the folded corner on
  the page, so "Bookmark added." can go.

## 3. Every current call site

Refresh cost: "pill" = a fast refresh to draw the black box over the screen;
"+full" = the next screen does a full flashing refresh to clean it up; "row" =
a fast partial refresh of the 24 px status row.

| Where | Today | Proposed pattern | Copy | Work change | Refresh before → after |
|---|---|---|---|---|---|
| Opening a book for the first time (`EpubReaderActivity.cpp:290`) | "Indexing" pill, then full refresh | B, shown at once (always > 1 s) over the cover or last screen | Opening *title* | None needed at first; later, show the first page as soon as it exists (already done for chapters) | pill +full → row |
| Chapter build, big or far jump (`EpubReaderActivity.cpp:1857`, `:1816`, `:1962`) | "Indexing" pill, next page full refresh | B, shown at once (size known) | Preparing this chapter | Keep the current "show the page as soon as it is built" behaviour | pill +full → row |
| Chapter build, normal (`EpubReaderActivity.cpp:441`, after 1 s) | "Indexing" pill after 1 s, full refresh | B after 1 s | Preparing this chapter | Read taps during the build so a second page turn queues instead of being lost (open question 5) | pill +full → row (often nothing, as most finish under 1 s) |
| Jump to a percentage (`EpubReaderActivity.cpp:1816`) | Pill, whole chapter built first | B with count | Preparing this chapter · 40% | Stop on the target page instead of building all of it | pill +full → row |
| Background page counting | "…/…" in the status bar | A (keep) | …/… | — | none → none |
| Library first open / after card change (`LibraryListActivity.cpp:162`) | "Reading your books..." pill, screen frozen | D if no index yet; otherwise show the old list at once + B | Finding your books · 34 of 120 | Scan in steps between redraws; show the existing list while it runs | pill (blocking, can be minutes) → row |
| Library manual refresh (`LibraryListActivity.cpp:429`) | Pill, blocking | B, list stays usable | Finding your books · 34 of 120 | Same stepwise scan | pill → row |
| Library after deleting a book (`LibraryListActivity.cpp:521`) | Pill, full rescan | Nothing: remove the row in place | — | Remove one entry from the index instead of rescanning the card | pill → none |
| Shelf covers on the Reading shelf (`LibraryListActivity.cpp:1530`) | "Loading" pill, up to 10 covers × 2–8 s, blocking | A, like list covers | — | Make them one at a time in quiet moments, as list covers already do | pill (up to ~80 s blocking) → none, one redraw at the end |
| List covers (`KaftList.cpp` ~167–237) | Clock placeholder | A (keep) | — | — | — |
| Settings › Refresh library (`SettingsActivity.cpp:577`) | Pill, then "done" pill, 1 s pause | C | Finding your books · 34 of 120 → 120 books found | Same stepwise scan | 2 pills + 1 s → C (bar every 10%) |
| Settings › About storage (`AboutActivity.cpp:195`) | "Loading" pill before the screen shows | A: draw About at once, "…" in Storage used | … | Count used space in steps after drawing | pill → one row redraw when done |
| Settings › OPDS error (`OpdsSettingsActivity.cpp:267`) | "Error" pill | E, or the designed error screen if action is needed | Couldn't reach the server | — | pill → row |
| Clippings list (`EpubReaderClippingListActivity.cpp:212`) | Clears the whole screen, then pill | Nothing: open the sheet, show rows as they are read | — | Read the first page of clippings only | full clear + pill → none |
| Going to sleep (`SleepActivity.cpp:717`) | "Going to sleep" pill over the page | Nothing: the sleep screen is the sign | — | Show the cover first (already Kaft rule), then save | pill → none |
| Silent restarts (`main.cpp:201`, `:222`, `:231`) | "Loading" pill, then restart | B on the current screen, taps ignored | One moment | — | pill → row |
| Bookmark toast (`EpubReaderActivity.cpp:2080`) | Pill | None: the folded corner is the confirmation | — | — | pill → none |
| No dictionary set (`EpubReaderActivity.cpp:2084`) | Pill | E | No dictionary on the card | — | pill → row |
| Damaged font (`EpubReaderActivity.cpp:2093`) | Pill | E | This font is damaged | — | pill → row |
| Clipping saved / failed (`EpubReaderActivity.cpp:2097`) | Pill | E only when the highlight isn't visible; failure always | Highlight saved / Couldn't save highlight | — | pill → row or none |
| Sync failure (`EpubReaderActivity.cpp:1737`, `:2122`) | Pill | E | Couldn't save your place | — | pill → row |
| Clock sync in the reader (`EpubReaderActivity.cpp:1646`) | "Syncing time..." pill | B | Setting the clock | — | pill → row |
| Index failed (`EpubReaderActivity.cpp:1744`) | Pill | Designed error screen | Couldn't open this book | — | pill → error screen |
| Dictionary lookup (`DictionaryDefinitionActivity.cpp:739`, `DictionaryWordSelectActivity.cpp:156`) | Pill | B in the dictionary sheet's own header, or E for "not found" | Looking up *word* / No entry for *word* | — | pill → row |
| Image viewer (`BmpViewerActivity.cpp:180`, `:405`, `:448`) | Pill with bar, "Done"/"Failed" pills | B with % while decoding; E for the result | Opening image · 50% | — | 3–4 pills → row |
| Plugin toasts (`PluginEvents.cpp:445`) | Pill | E | (plugin's text) | — | pill → row |
| Clock sync, SD update, clear cache (`StatusMessage.*`) | Flow screen | C (keep) | — | — | — |

## 4. First start, and after adding books or fonts

### First start today

Everything runs before the first screen, with no sign of life after the
splash: build 9 UI font sizes, walk the whole card and read every book's
details (0.3–1 s per book), then make Reading shelf covers (2–8 s each, up to
10). A tester saw about 15 seconds of a frozen splash, and a large card could
take minutes.

### First start, proposed

1. **Splash** (as now), one full refresh.
2. **Getting Kaft ready** (pattern D) appears right after the splash if the
   remaining work is more than about a second. One full refresh.
   - ✓ Preparing fonts — the interface sizes are built. Only the sizes the
     first screens need are built here; the rest are built the first time
     they are used.
   - ● Finding your books 34 of 120 — the count comes from a quick first pass
     that only lists file names (fast), followed by reading each book's
     details. The count shown is the second pass.
3. **The Library appears as soon as the list of books is known** — before
   all the details and covers. Books whose details aren't read yet show their
   file name ("the-name-of-the-wind.epub" shown as "The name of the wind") and
   a clock cover; the status row says "Finding your books · 34 of 120".
   Details and covers fill in a page at a time, with one redraw per page, while
   the person can already scroll and open books.
4. Opening a book during this pauses the background work; it resumes when
   the person comes back to the Library or the device is idle.

Result: the person sees their books in a few seconds instead of after 15 s
(or minutes), and every later second is spent with something useful on
screen.

### After adding books (card changed)

- Kaft shows the Library it knew, at once.
- The status row says "Finding new books" and the new books appear in the
  list as they are found (with clock covers), with one redraw per page.
- Removed books disappear in the same redraw.
- No Getting ready screen — unless the old index can't be used at all
  (for example, a different Kaft version), in which case it's step 2 above.

### After adding fonts

- The font appears in the font list right away, by file name.
- The first time it is chosen, the book redraws with it; if that takes more
  than a second, the status row shows "Preparing *font name*". The current
  page stays visible until the new one is ready.

## 5. What needs engineering, and in what order

Some patterns are purely visual (draw something else in the same spot at the
same moment). Others need the work itself to run in small steps so the
screen stays alive. Sorted by how much the reader feels it.

| # | Change | Kind | Impact | Effort |
|---|---|---|---|---|
| 1 | **Status line** (pattern B) and **quiet confirmation** (E) as one shared drawing, then swap every pill for it; remove the bookmark toast and the forced full refresh after build pills | Visual | High: kills the pill everywhere in one go | Small–medium (one new drawing, ~35 call sites, mostly mechanical) |
| 2 | **Shelf covers in quiet moments**, like list covers already do | Engineering, existing pattern | High: removes the longest blocking wait after first start | Small (copy the list-cover approach) |
| 3 | **Library scan in steps, with the old list shown meanwhile** | Engineering | High: first start, card changes, manual refresh, Settings refresh | Medium–large (the scan holds the card; it must pause for page draws and book opens) |
| 4 | **Getting ready screen** (D) for first start, and building only the font sizes needed first | Visual + small engineering | High for first impressions, felt once | Medium (needs the stepwise scan from #3 to show counts) |
| 5 | **Delete without rescanning** | Engineering | Medium | Small |
| 6 | **About: draw first, count storage after** | Engineering | Low | Small |
| 7 | **Clippings list without clearing the screen** | Visual | Low | Small |
| 8 | **Reader: queue taps during a chapter build; stop at the target page on percentage jumps** | Engineering | Medium (page turns feel lost today) | Medium (input during a build touches heap and display ownership) |

**Suggested build order:** 1 → 2 → 3 → 4, then 5–8 as small follow-ups.
Step 1 alone removes every black pill and gives the owner something to judge
on the device within one batch. Steps 2 and 3 remove the long waits; step 4
then has real progress to show.

## 6. Open questions for the owner

1. **Where exactly does the status line sit?** Proposed: the status row at the
   top, replacing the screen title (or centred between time and battery where
   there is no title). Alternative: the bottom of the screen, near the pager.
   A Figma frame for each of: Library, reader (status bar shown and hidden),
   Settings, a sheet, would settle it.
2. **Status line gray:** secondary (quiet, may be missed) or primary (clear,
   louder)? Proposal: secondary for waiting, primary for confirmations and
   errors.
3. **Getting ready**: leave for the Library as soon as books are found (covers
   still coming), or wait until every step shows ✓? And should it show the
   Kaft version at the bottom?
4. **The 1 second rule:** happy with "nothing under a second", knowing a slow
   tap gets no message for that second? (The pressed state still shows.)
5. **Page turns during a chapter build:** today a second tap is dropped. Should
   it be remembered and applied after the build (turn two pages), or ignored
   on purpose?
6. **Books without details yet** during first start: show the tidied file name
   as the title, or hide them until their details are read (fewer, but
   correct, rows)?
7. **Copy**: "Finding your books" vs "Looking for books"; "Preparing this
   chapter" vs no text at all in the reader (just "…/…" in the page count and
   the page appearing). The reader is the one place where even a quiet line
   might be too much.
8. **Done states:** does a finished Settings refresh need "120 books found",
   or just return to Settings?

## Appendix: code pointers

- Pill drawing: `src/components/themes/BaseTheme.cpp:787` (`drawPopup`),
  `:816` (`fillPopupProgress`). Kaft doesn't override it.
- Reader build rules: `src/activities/reader/EpubReaderActivity.h:213-215`
  (`BUILD_POPUP_PAGE_THRESHOLD` 20 pages, `BUILD_POPUP_BYTE_THRESHOLD` 96 KB,
  `BUILD_POPUP_DEADLINE_MS` 1000). The deadline already shows the pill only
  after 1 s for normal builds; the next page is then forced to a full refresh
  (`showBuildPopup`, `EpubReaderActivity.cpp:439`).
- Status-row text precedent: `src/activities/reader/LinkNoteTitle.h`
  ("Connecting Bluetooth…" in place of the status bar title).
- Page count placeholder: `src/components/themes/kaft/KaftStatusBar.cpp` ~222.
- Cover placeholder and background list covers:
  `src/components/themes/kaft/KaftList.cpp` ~167-237 (`kaftBookCover`), and
  `LibraryListActivity::loop` making one thumb per quiet pass.
- Blocking shelf covers: `LibraryListActivity::makeShelfCovers`
  (`LibraryListActivity.cpp` ~1520).
- Flow screens: `src/components/StatusMessage.h` (`drawStatusMessage`,
  `drawStatusProgress`).
- Strings today: `lib/I18n/translations/english.yaml` (`STR_LOADING_POPUP`
  "Loading", `STR_INDEXING` "Indexing", `STR_LIBRARY_REBUILDING` "Reading your
  books...", `STR_BOOKMARK_ADDED` "Bookmark added.").
