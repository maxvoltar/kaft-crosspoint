# Theme notes

Working notes for Kaft: a CrossPoint fork for the Metalio E-Ink 4 Plus (and,
as an experiment, the Xteink X4 Pro, see [X4PRO-NOTES.md](X4PRO-NOTES.md)) with
its own theme ("Kaft", which started as a copy of Lyra). Not for upstream.
[README.md](README.md) is the introduction; this file is for whoever works on
the code.

Built for the 4 Plus or better: features may assume PSRAM, the 16-level gray
UI, .ttf fonts and touch. Only .ttf/.otf fonts are used.

## What this branch adds

- `src/components/themes/kaft/` holds the theme. `KaftTheme.h` has the
  design numbers (`KaftMetrics`), `KaftTheme.cpp` the drawing code.
- Kaft is the only theme. CrossPoint's other themes (Lyra, Lyra Extended,
  RoundedRaff, Cover Grid home) and the UI Theme setting are deleted.
  `UITheme::reload()` in `src/components/UITheme.cpp` picks Kaft on boards
  with PSRAM and falls back to the plain `BaseTheme` (Classic) elsewhere, so
  other board builds still compile and run. `UITheme::isKaft()` replaces the
  old `uiTheme == KAFT` checks. Kaft is built on `BaseTheme`, so that stays.
  An old settings file with a `uiTheme` key loads fine: the key is ignored and
  dropped on the next save.
- `platformio.simulator.ini` holds the desktop preview setup.
- Text is always smoothed; there is no option (owner, 27 Dec 2026). A saved off value is ignored.
- Experiment: book pages are drawn as one gray frame,
  as the menus are (`renderContents` in
  `src/activities/reader/EpubReaderActivity.cpp`). Delete that one block to undo.
  A picture's two gray planes are added to the same frame
  (`GfxRenderer::recordGrayPlanes`), so a picture page takes one refresh (two
  the first time, while the picture is decoded: placeholder, then picture). In
  night mode, pages with pictures still use the black and white base plus gray
  overlay.
- Fewer refreshes and shorter waits (trials, see
  `docs/proposals/performance-audit.md`): opening a book
  (`ReaderActivity::create`) and returning to the Library
  (`ActivityManager::goHome`) use no clean flash; letting go of a light slider
  does not either (`FrontlightPanelActivity::loop`); the Plus build no longer
  waits 250 ms for USB serial at start, and the SDK reads touch once the
  controller has settled instead of blocking 300 ms.
- Quick taps on the Plus: the touch controller stays at its full scan rate while the
  reader is awake (`InputManager::startPlusTouch()` in the SDK). By default it slows
  down when nobody touches it, and a tap has to be seen twice to count. Uses about 4 mA
  more by the controller's datasheet; `prepareForDeepSleep()` lets it slow down again.
- Scale, XS to XL (Settings > Display > Scale; 4 Plus and X4 Pro): the size of the whole interface, applied at once.
  `interfaceScale` in `src/CrossPointSettings.h`, with the Kindle version's steps relative to its M (0.78, 0.89, 1,
  1.11, 1.28). At XL (Figma 724:21592) labels are cut with "…" in the control panel's sliders and on tiles, the menu's
  "Advanced" breaks at the soft hyphen in `STR_ADVANCED_SETTINGS_TILE`, and Button mapping shows its words without the
  drawing. `GfxRenderer::setUiScaleFactor` multiplies the board's `uiScale`, and
  `SdCardFontSystem` sizes the UI fonts with it. Cover thumbnails are made again at the new size.
  Book pages keep their size: `Section`, `Page::render`, dictionary pages and the page margins count in the board's own
  units inside a `GfxRenderer::BookScope`. `Page::render` takes its position in the caller's units; compare a tap with
  something on a page through `uiToBook`, and place something on a page through `bookToUi`. The in-book status bar
  follows Scale, so a new Scale lays the open chapter out again.
- UI font size, 75–125% (Settings > Display > UI font size):
  `uiFontScale` in `src/CrossPointSettings.h`, applied in
  `src/SdCardFontSystem.cpp` (`rebuildScaledUiFonts`, `scaledUiPoints`).
- Text weight, Normal to +3 (Settings > Display > UI text weight; for books,
  reader menu > Font > Weight): `uiTextWeight` and `readerTextWeight`
  in `src/CrossPointSettings.h`. Only .ttf/.otf fonts get it: FreeType grows
  each outline before it is rasterized (`applyRenderOptions` in
  `lib/EpdFont/TtfEpdFont.cpp`), so edges stay smooth and spacing is kept.
  With another reader font the row in the Font sheet is disabled and says why
  (`EpubReaderActivity::fontWeightWorks`): a `.cpfont` file, or the built-in Noto Sans on
  readers without Allo. With Publisher fonts on, the book's own fonts take the weight, so the
  row stays on for a book that has them.
  Text weight for the interface does the same with a `.cpfont` UI font,
  or the built-in bitmaps if Allo failed to load (`SdCardFontSystem::uiFontTakesWeight`, in
  `SettingsActivity::buildScreen`).
- Menus drawn over a screen keep the gray edges of the text underneath
  (`grayInkCurrent_` in `lib/GfxRenderer/GfxRenderer.h`).
- Status bar: the book progress bar is cut into chapter segments
  (`loadChapterMarks` in `src/activities/reader/EpubReaderActivity.cpp`,
  drawn in `BaseTheme::drawStatusBar`). Book progress shows page numbers or a
  percentage (`statusBarProgressUnit`), never both, of the chapter or the book
  (Hide, Chapter, Book, on Chapter Page Count's stored key). Older files with
  only the book percentage on get Percentage and Book; with both on, the page
  numbers stay. Book pages are estimated (`estimatedBookPage`), which settle as more chapters are laid out.
  Until the first estimate (8 KB of laid-out text), Kaft shows "…/…". Kaft's
  title sits against an empty side and is centred when both sides match. The title can be the book's name, the
  chapter's, or both ("[book] - 3. [chapter]", `src/util/BookChapterTitle.h`). The number is the one in the
  chapter's own name, written one way ("Chapter 3: Storm" gives "3. Storm"); a name without one gets none, as a count
  of contents entries would include the cover. A chapter named like
  the book is left out. When both don't fit, Kaft cuts each name short on its own.
  Books with more than 1000 contents entries get no segments. Kaft reserves
  the Medium bar's height for every thickness (`KaftTheme::statusBarReserve`),
  so changing it does not lay the book out again. The gap between the page area
  and the status bar is about 20 design px with Medium (as designed), 22 with
  Thin and 18 with Thick. Kaft draws the
  marks 1 design px (2 panel px) wide and skips marks closer than the bar is
  thick; the fill is always black. It ends straight when the bar has chapter marks and round when it has none,
  also on the Library's and the message screens' bar (`kaftProgressBar`; owner's pick, 28 Dec). The icons and labels
  sit 2 Figma px in from the bar's ends, and the header status row's by as much.
  On B/W pages the track is a thin black line (never a dither), except on four-tone panels: there the bar is black in
  the B/W page and its track is lightened in the smoothing pass
  (`fillRoundedOverlayGray`, `StatusBarExtras::overlayGrayTrack`). On the X4 Pro (UC8179) that track is flat gray, the
  tone of the Library's bar (`OverlayGray::Flat`, `docs/eink-refresh.md`). The
  reader's bar is measured from the glass edge, not the board's bottom inset, like the tab bar, and Kaft ignores the
  board's `statusBarOffsetY` (`UITheme::getStatusBarOffsetY`; only the EEGO A4 has one, so
  its page text area is a little shorter).
- Hidden selection (touch boards, always on; the "Hide selection until button
  press" setting was removed): lists show no cursor until Up, Down, Left,
  Right or Confirm is pressed; a touch hides it again. State in
  `src/components/FocusVisibility.h`, set in `src/MappedInputManager.cpp`,
  applied through the shared theme tokens (`src/components/UIThemeTokens.h`).
- Allo is the default UI font (Settings > Display > UI Font > Allo; an SD font
  still overrides it). Its bytes are compiled into flash from
  `lib/EpdFont/builtinFonts/allo/allo_ui.h` and loaded by `loadBundledUiTtf` in
  `src/SdCardFontSystem.cpp`. The bundled file keeps Allo's full character
  set. The Metalio build has no bitmap UI fonts, so Allo is its only UI font;
  on other boards the built-in bitmap fonts cover missing glyphs.
  To update Allo from GitHub: `pip install fonttools brotli`, then
  `python3 scripts/update_allo.py` (or `... v1.2.3` for a tag), rebuild, and
  commit the regenerated `allo/` folder.
- TrueType fonts show their ff, fi, fl, ft, tt and tf ligatures and the
  three-letter forms (`LIGATURES` in `lib/EpdFont/TtfEpdFont.cpp`), in the
  interface and in books. Allo has all of them except those with an i or l.
  Text with letter spacing shows none. `.cpfont` files have only ff, fi, fl,
  ffi and ffl.

- Boot, sleep and crash screens: `drawStatusScreen` in
  `src/activities/boot_sleep/StatusScreen.cpp` (icon, title, subtitle
  from `tr()`). The boot screen and "Couldn't read the SD card" draw in `onEnter()`, outside `render()`, so they
  begin a gray frame themselves; without one all edges are hard. The sleep screen with text is still black and
  white. Image sleep screens (cover, custom) show no screen before the
  image: the panel goes white, then the image is drawn, in portrait. The brand line "CrossPoint Kaft fork v" is
  in `BootActivity.cpp`.
- Leave the page as it is (a Sleep screen choice, `QUICK_RESUME` in the code) keeps the screen and
  adds a moon in the corner. If the screen is in grays,
  `renderLastScreenSleepScreen` adds the moon in a gray frame over the recorded
  levels, so only the moon's square changes.
- Version: Kaft has its own number, `[kaft] version` in `platformio.ini`
  (`[crosspoint] version` stays the upstream version). `scripts/git_branch.py`
  turns it into the string the device shows: `0.1.0` for a release build
  (`KAFT_RELEASE=1`, set by `.github/workflows/kaft-release.yml`), otherwise
  `0.1.0-dev.<commit count>-<commit>` with a `+` for uncommitted changes. The
  updater reads this repository's releases and looks for
  `kaft-<tag>-<board tag>.bin` (`src/network/OtaUpdater.cpp`):
  `metalio_eink4_plus` or `x4pro`. Release tags are the bare version. The
  README has the release steps.
- Icons are one small font (133 glyphs, 35 KB), packed from the Figma SVGs in `assets/kaft/icons/` by
  `python3 scripts/make_icon_font.py` (needs `pip install fonttools skia-pathops`; node ids in its header). To add an
  icon: export its SVG there, add it to `ICONS` in the script and run it. It writes `components/icons/iconFontData.h`
  (the font, only for `IconArt.cpp`) and `kaftIcons.h` (one `IconArt` per icon: a glyph per tone and the ink's
  bounds). `drawIconArt` (`src/components/IconArt.h`) draws one at any size through FreeType, with the gray edges text
  has. Builds without `CROSSPOINT_VECTOR_FONTS` don't draw them; no Kaft build is one.
- The titles of the boot, sleep and crash screens ("Kaft", "Shhh...", "System crash") are glyphs of the icon font
  too, outlined from Figma: `title-*.svg`, on the design's 278 x 52 text box.
- Wi-Fi icon in the header status row (`wifiIcon` in `KaftStatusBar.cpp`): black parts show the signal, in the same
  four levels as the network list, read when the row is drawn or a status line is painted in it (a change of strength
  alone redraws nothing). With the radio on and no connection (looking, joining, or after a drop) all parts are gray
  (owner's pick, 28 Dec). Off is crossed out. The reader's own hotspot shows the full icon.
- The clock in the status row follows the time (Plus and X4 Pro): `statusline::clockBehind()`, polled in `main.cpp`,
  asks for a redraw when the minute changes. Not on a book page or a menu over it, where a redraw renders the page
  again, not while a screen is busy (`preventAutoSleep()`: typing, transfers, updates, a connected USB drive), and
  not on other readers, where it could flicker.
- Reader status bar and the top status row of list screens: `KaftStatusBar.cpp`
  (`KaftTheme::drawStatusBar`, `drawHeaderStatusRow`). The 16-level grays are
  flat tones (`CROSSPOINT_GRAY_UI_FULL_TONE` in `platformio.ini`;
  `GfxRenderer::tintGray`). Full-tone grays add gray copies to cover
  thumbnails, so thumbnail cache files are bigger. The status row's Bluetooth
  icon follows the page turner setting (off glyph when off), then shows
  disconnected or connected; the radio itself only runs while a remote may link.
- UI sizes (design px): status bar 50 (padding 16, row 18), title row 52 plus
  a 1 px divider below it (`headerHeight`), tab bar 72 (padding 16, items 40,
  icon 24).
- Screen header (Figma "Header"): `kaft/KaftHeader.cpp` overrides
  `drawHeader` (title row, divider). On touch boards the back button is the
  filled chevron-left in a 40 px box at x=8 and the title starts at x=52; the
  Library home title also starts at 52, after the logo box. OPDS catalog
  screens use `drawSearchHeader` (the same title row with a 40 px search box
  at the right). With no tab bar, the old tab roots
  (Settings, Transfer) draw a back arrow home (`BaseTheme::tabRootsHaveBack`). The file browser's header shows only the
  current folder's name; the path is a breadcrumb bar at the bottom (Figma "Folder: empty",
  `hasBreadcrumbBar` / `drawBreadcrumbBar`, 57 px, 15 px SemiBold names with chevrons). A path that
  fits shows at natural width; a longer one keeps the last name whole and gives the others equal
  shares, cut with "…"; more than five pieces drop the middle folders behind a "more" icon (a tap
  on it opens the nearest hidden folder). Tapping an ancestor opens it. The top level has no bar
  (`FileBrowserActivity::breadcrumbHeight`). An empty folder shows the
  96 px file icon and "No files found" (`EmptyIcon::File`).
- Library home (Figma "Library — reading now"): on Kaft the Library is the
  home screen (`ActivityManager::goHome`; `HomeActivity` is removed). `BaseTheme`
  hooks `hasLibraryHeader` / `drawLibraryHeader` (logo, "Kaft"; on the right add books,
  a divider one panel px thicker than the horizontal ones, as it reads lighter (`kaftGrayFill` keeps a line's
  thickness in whole design px whichever way it runs, plus `extraPx`), settings and the control panel last, where the reader has it), `drawSegmentedFooter` (Reading / Unread / Finished,
  40 px, in a 72 px band where the tab bar was) and `drawReadingShelf`
  (`kaft/KaftLibrary.cpp`: a carousel of the Reading books, most recent
  first and in front, no wrap; up to two neighbours peek out on each side,
  faded toward paper 25% / 50% as in Figma. The stack keeps 24 px free above and
  below (`PAD`); the front cover grows to 194 x 291 for it when the text is short.
  Below Scale M it fills the height that the smaller text leaves, up to 3/4 of the screen's short side wide, and
  the neighbours move in to stay on the screen (`shelfFillsHeight`).
  Where a cover stands on another one, here and in a series' stack, that one shows in its rounded
  corners (`GfxRenderer::copyCorners`).
  Covers and the progress bar have rounded corners; cover art gets a tone curve (level^1.5) because it reads
  dark on the panel. Under the cover: title, author and "Page X of Y (Z%)",
  or "N% read" until the book has been opened on this firmware. Welcome
  text on an empty card). Taps between the header and the bottom band open
  the front book; left or right of its cover they step the carousel. The
  page count is the reader's status-bar estimate, cached in the book's
  `pages.bin` (`src/util/BookPagesFile.h`) when the book is left or the
  device sleeps (`ReaderActivity::cacheLibraryState`), and removed while the
  current layout has no estimate. The
  progress line uses Allo at wght 600 (`UI_CAPTION_FONT_ID` in
  `src/UiFontIds.h`, its own FreeType face in `SdCardFontSystem`). The home
  header has a divider only on Unread and Finished. Cover frames hug the
  art (thumbs are made 5/3 of the slot width tall, since generation fits art
  in a 0.6-wide box). The activity side is the `kaftShelves()` mode of
  `LibraryListActivity`; it reuses the Recent / Title / Author tab slots.
  Read state: Reading = in `RecentBooksStore` (10 books) and not finished;
  Finished = in `ReadStateStore` (`/.crosspoint/finished.json`, 200 paths,
  set at the end of a book by both readers or from the book sheet); Unread =
  the rest. Unread and Finished are title-sorted index rows through the
  search-filter path. Long press opens the book sheet (Mark as finished or
  unread, Book details, Remove from device); a Reading book offers both Mark
  as finished and Mark as unread (unread drops it from `RecentBooksStore` and
  keeps the place in the book). The shelf makes its own cover
  thumbs at the front cover's size, after the Library is on screen
  (`makeNextShelfCover`, one book per quiet loop pass, as list covers). The
  shelf shows the lists' gray box with a 48 px clock on the front cover
  (`ReadingShelfSpec::frontPending`, `kaftLargePlaceholder`) and "Making
  covers" in the status line until the covers it shows are done, then redraws
  once; a book without a cover has the Kaft logo in place of the clock (front cover only), also on the
  catalog's book page (`drawCoverPlaceholder`); covers further along the
  stack are made without a redraw. Search, manual rebuild and the online icon are not on the Kaft
  Library; OPDS stays a row on Add books, with the cloud icon (`UIIcon::Cloud`).
  While the Library is open, the whole book index sits in PSRAM
  (`LibraryIndexFile::loadIntoPsram`, about 300 bytes a book, up to 2 MB), so
  Unread, Finished and search do not read the card field by field. It is
  freed whenever the index closes: leaving the Library, and before every
  rebuild, so changed books are never read from an old copy.
  For quick page turns and a quick return from a book, the stack keeps the
  gray copies of up to seven cover thumbs in PSRAM (about 220 KB each, up to 400 KB below Scale M, also
  while reading) and draws each in one pass (`shelfCover` in
  `KaftLibrary.cpp`, `GfxRenderer::drawGrayImage`). `releaseReadingShelf`
  drops them when cover files may have changed: the index is rebuilt on the
  way into the Library, or shown covers were just made. This relies on thumbs only
  being written when they are missing. A thumb without a gray copy is drawn
  from the card each time. A thumb's 1-bit picture and its gray copy come
  from one decode of the cover (`BmpStreamWriter::copyRowsTo`; the gray copy
  waits in PSRAM, `GrayThumbBuffer` in `Epub.cpp`, until it is appended). Kaft also skips the pinned-books
  lookup (`resolvePinned`) on the way in; its shelves pin nothing.
- A gray frame the panel fails to draw is drawn again
  (`GfxRenderer::displayGrayFrame`). Without this the black-and-white
  fallback showed every gray as solid black over a half-finished refresh.
- Empty Library tabs (Figma "Unread: empty", "Finished: empty", "Reading: nothing opened yet"):
  `BaseTheme::drawEmptyState` / `KaftTheme::drawEmptyState` (`kaft/KaftLibrary.cpp`) draw a 96 px
  icon (tertiary gray, from `assets/kaft/icons/empty-*.svg`),
  an 18 px SemiBold title and a 14 px line in text/secondary, centred in the area between the title
  row and the bottom band. `LibraryListActivity::drawKaftChrome` calls it for Unread and Finished
  with no books, and the Reading shelf's `NothingReading` mode uses it. "Welcome" (no books on the
  card at all) is unchanged.
- Book details (Figma "Book details"): `activities/library/BookDetailsActivity`, a
  `UiListActivity` of themed rows (the same "List Item" rows as Settings, value in Medium), opened
  from the book sheet. One row per fact the book has; rows with no value are left out: Title,
  Author, Status (Unread / "Reading (34%)" / Finished, the Reading shelf's page estimate), Rating,
  Chapters, File name, then for EPUBs from `Epub::loadSyncMetadata` (read once in `onEnter`): Language
  (`Epub::SyncMetadata::language`, shown with the UI language list's name when it has one), Series,
  an indented "Book in series" row (`UIIcon::BookInSeries`, gray `child-tertiary` icon), ISBN, ASIN.
  Last comes Description, the book's own `dc:description` (at most 8 KB, only read for this screen):
  as much as one screen holds, and a tap opens all of it in `DictionaryDefinitionActivity`, as on the OPDS
  book page.
  The book does not say how many books its series has, so "Book in series" shows the position only
  ("1", not "1 of 4"), or "Not set". Title and "Book in series" end in the Next triangle and can be
  changed. Title opens the keyboard; the typed title is kept by `BookTitleStore`
  (`/.crosspoint/titles.json`) and only changes what is shown: the Library (search finds the book by
  it, and Unread and Finished place it by it), the Reading shelf, the reader's menu and status bar, End of book and Hidden
  books. An empty title gives the book's own back. The number opens `BookNumberActivity`, a full screen with
  Go to %'s number field and keypad (0 to 999), and is kept by `BookSeriesStore`.
  Rating is five stars (`ListRowSpec::rating`, `kaftStar`), 0.5 to 5 in half steps, kept by `BookRatingStore`
  (`/.crosspoint/ratings.json`; no entry = not rated). The stars are 24 px here, 32 px from one to the next,
  and 32 px on End of book, 40 px from one to the next. Half a star is too small to tap, so a tap gives the
  whole star and the next tap half of it; a tap on a half first star removes the rating. With buttons,
  Confirm adds half a star and starts again after five. The rating shows only here and on End of book.
  Chapters shows how many the book has, with the Next triangle, and is left out for a book with none. The
  number comes from `Epub::countTocItems`: the book's cache, or else only its table of contents, so looking at
  a book that was never opened builds nothing. A tap opens `BookChaptersActivity`, a full-screen list built by
  `TocRowWindow` (`activities/reader/`), the same row builder the reader's chapter list uses; the
  rows do nothing when tapped. It loads the book (building its cache if it has none). This row replaced the
  Information / Chapters control that was under the title (owner's call, 31 Dec 2026), so Figma's older Book
  details frames still show that control.
- Header spacing follows the Figma "Header" component: status bar 42 px, then a 49 px header
  (title row 40, 8 below it, divider), so the divider sits at y=91 (`headerHeight` 111,
  `drawBand`'s `padDesign`). This moved every Kaft titled screen up about 11 design px. The
  segmented header keeps its old 12 px pad, so its title row moved up by the same amount as the
  divider. The "Folder: empty" frame was left alone.
- No swipe actions (owner's call): rows have no swipe-to-delete. The
  long-press sheets have these actions instead: Remove from device (Library
  book sheet), Rename and Delete (Files, Bookmarks). A sheet never lists what a plain tap already does (owner's
  rule), so neither has Open. The first action is black unless it is the only one, as in Kaft for
  KOReader. `UiListActivity::handleSwipeDeleteInput` does nothing under
  Kaft; CrossPoint's swipe-to-delete code stays in place so updates merge
  cleanly.
- Delete is instant (owner's call: "Instant, no confirm"): Remove from device
  in the Library book sheet and Delete on a file in the Files sheet delete at
  once, with no confirm screen and no undo. The list redraws in place and the
  next row takes the deleted one's spot
  (`LibraryListActivity::promptDeleteBookByPath`,
  `FileBrowserActivity::deleteSelected`). Deleting a bookmark or
  clipping still asks, on a sheet with one Delete button and no Cancel. So does
  deleting a folder: a second sheet names it, says everything inside
  will be deleted, and has one Delete button (owner: "show a second action
  sheet where the user needs to confirm"). A tap outside, Back or a swipe
  down keeps the folder.
- Renaming a book in Files keeps its state: cache (reading position),
  bookmarks, clippings, recents, the finished mark and the sidecar files
  (`.key`, `.rights`, `.meta.json`) follow the new name
  (`FileBrowserActivity::renameSelectedFile`).
  A folder's hold sheet has Rename too (Figma comment on "Files: hold a folder"). It uses the same
  keyboard screen; the folder is renamed with `ClippingStore::moveBook` (clippings of every book
  inside follow), then each book and image inside gets its cache, bookmarks, recents entry, finished
  mark, sleep-sync book and open-book path moved (`FileBrowserActivity::renameSelectedFolder`,
  `moveBookState`). A failed cache or bookmark move only logs: the book is already in place and
  rebuilds its cache. The Rename screen (Figma "Rename file") shows the current name in quotes at the
  right of the header (`KeyboardEntryActivity::setHeaderValue`) and a clear button in the field
  (24 px `clear.svg`, tap empties the text; shown on Kaft while there is text;
  `showsClearButton`). The field is the designed rounded box (see Keyboard below).
- Scrolling full-screen lists (owner's call: only sheets that cover part of
  the screen turn pages). A swipe scrolls as far as the finger moved, in whole
  rows, at least one and at most a screenful (`UiListActivity::swipeRows`,
  `rowsForSwipeTravel`; the Wi-Fi list calls the latter itself); the grid
  moves by rows of covers. One fast refresh per swipe. The side buttons move
  the highlight and the list follows. The row that does not fit is cut off at
  the bottom (`UiListActivity::themedPartialRow`), and the scroll indicator at
  the right shows where you are (Figma 666:26100: a rounded thumb, full black by the owner's pick, without a track, 4 wide,
  4 from the right edge and from both ends of the list; `kaftScrollThumb` in `KaftList.cpp`, also used by
  the option picker).
- Book covers in lists (Figma 107:11622, "List Item" with a Cover): Unread
  and Finished rows show a 32 x 48 cover in place of the book icon, radius 4,
  a 1 px edge that darkens 10%, the shelf's tone curve; text starts at 60 px
  and the row is 76 + divider (title and one author line; the same height
  without an author). Placeholders
  (surface/placeholder, `KaftShade::PLACEHOLDER`, icon in
  `KaftShade::SECONDARY`): a clock while the thumb is still being made, the Kaft logo when the
  book has no usable cover. The icon is centred in panel pixels; a series
  stack without art yet has it in the middle of the whole stack on readers with four tones or no grays, where the
  covers' edges do not show. `BaseTheme::ListRowSpec::cover` / `coverPath`
  carry it, `UiListActivity::rowCover` supplies it, `drawListCover` in
  `KaftList.cpp` draws it. Thumbs are `thumb_<px>.bmp` in the book's cache
  folder at `listCoverThumbHeight` (5/3 of the box width, as the shelf). Each
  build checks the visible rows' thumbs on the card; `LibraryListActivity::loop`
  makes missing ones one per quiet pass (no frame waiting, no input), under
  the render lock, then redraws the page once (each logs its time: "list
  cover ... ms"). A book that fails for good gets an empty thumb file, so it
  is not parsed again; one that ran out of memory is tried again on a later
  build. While one book's thumb is made the main task does not read input
  (the owner measured about 2 s per book on the first build).
  Covers zoom to fill (owner's call): `kaftBookCover` crops the thumb to 2:3
  around its centre and scales it down to the box. JPEG and PNG thumbs are
  cover-scaled, so they always fill; GIF and XTC thumbs are fit-scaled and
  `drawBitmap` does not enlarge, so a wide one can leave gray bands. For
  speed, thumbnail JPEGs decode at 1/2, 1/4 or 1/8 scale when that is still
  at least the output size (`JpegToBmpConverter`, `reducedDecode`).
- Grid view (Figma 338:60307), chosen in Settings > Library ("Show books as":
  List or Grid, `CrossPointSettings::libraryView`, key `libraryView`): Unread
  and Finished as three columns of 2:3 covers, 16 px apart and from the edges,
  title (bold) and author centred under each. As many rows as fit show (two
  in portrait), then the next row cut off at the bottom.
  `BaseTheme::hasBookGrid` / `bookGridPageSize` /
  `bookGridCell` / `bookGridThumbHeight` / `drawBookGridCell` in
  `KaftLibrary.cpp`; covers through the same `kaftBookCover` and the same
  lazy thumbs as the list, at the grid's size. The activity keeps the list
  machinery (selection, taps, long press for the book sheet, swipes) and
  `LibraryListActivity::alignGridRow` keeps a whole row at the top.
  Button focus draws a 2 px dark ring 3 px outside the cover, radius 6
  (Figma 556:22319).
- Book series (Figma 594:95017 list, 639:13960 grid, 594:95356 / 594:96008
  a series' own list and grid, 107:11259 Reading): the index stores each
  book's series and number (`calibre:series` or EPUB 3 `belongs-to-collection`,
  else the end of the title, "(Series Book 3)" or "(Series, #3)", as
  `library::seriesInTitle` reads it; name blob fields 3 and 4,
  `LibraryIndexFile::readSeries`, CLIX format 3).
  On Unread and Finished, the books of a series with more than one book on
  the device become one entry under the series name
  (`LibraryListActivity::groupShelfSeries`): the covers of its first three
  books stacked, whatever shelf they are on (`kaftRowCover`,
  `ListRowSpec::behind`), its first book's author, and a black badge with the
  number of its books on this shelf (`kaftCountBadge`). Tap opens the series'
  own list (`openSeriesFor`; `drawValueHeader` with "4 books"): every book of
  it by number, the number before its title ("2. The Sign of the Four",
  `addSeriesNumber`), with Finished, a percentage or Unread (`rowValueFor`; the
  grid's third line, `valueLine`); Back returns. Holding a series does nothing.
  Reading shows "Series 2 of 4 by Author" in place of the author
  (`refreshReadingByline`, `ReadingShelfSpec::byline`).
  The book sheet's Add to series (a new one, or one on the device and then one
  of its free numbers) and Remove from series are kept by `BookSeriesStore`
  (`/.crosspoint/series.json`), which goes before what the book says.
  Hidden books stay out of their series. Needs "Use book metadata" on, except
  for a series set by hand; file names are not read for one.
- Library header (other themes' segmented header):
  `BaseTheme::hasSegmentedHeader` / `drawSegmentedHeader`
  (Kaft in `KaftHeader.cpp`). The theme draws the title (or the quoted search
  query, with a back arrow that clears it), refresh (touch boards), search and
  online-catalogs icons in 40 px boxes (online only with OPDS servers
  configured, and not on the Kaft Library; it calls
  `ActivityManager::goToBrowser`, as Home's OPDS entry does), and the
  Recent / Title / Author segments (32 px, 2 px apart, outer corners 8; the
  selected one is ink). No sort arrow: the design leaves it out, so the
  direction shows only in the list order.
  Segments are equal width, so long translations truncate. The activity
  hit-tests the rects it gets back. With no index (degraded) it falls back to
  a plain title. Other themes keep the FreeInkUI header and tab bar.
- List rows (Figma "List Item"): `kaft/KaftList.cpp` via `BaseTheme::hasRowList`
  and friends. `UiListActivity::drawRows` draws themed rows instead of the
  SDK list (which cannot draw gray two-tone icons or full-width dividers)
  and keeps the viewport and hit rects. Used by
  the file browser, the File transfer tab and the Library. Rows are one line
  (names truncate); File transfer rows add a two-line description, Library
  rows a one-line author (`UiListActivity::rowSubtitleLines`). A
  `ListItem::sectionHeading` becomes a 32 px heading band above its row
  (`rowListHeadingHeight`; Library letters/authors), and the Library also
  shows a clipped last row (`themedPartialRow`). The last row of a list has no
  line under it (`drawThemedRowList`; the reader's sheets likewise, but there it
  keeps the line above a full-width button or a pager at the foot). The Library draws no
  "x/y books" readout under a themed list; on touch boards the hold-help
  line (button boards only) goes too, so the list reaches the tab bar.
  The Wi-Fi network list (`WifiSelectionActivity`) also draws themed rows,
  through the shared `components/ThemedRowList`: the MAC address in a bar at the bottom, like the file
  browser's folder path,
  a leading signal icon (four levels, from -60, -70 and -80 dBm: `components/WifiSignal.h`), a
  trailing lock on encrypted networks and a trailing triangle on "Add hidden
  network...". A gray "Connected" (the radio is joined to it at scan time; the
  scan keeps a live connection) or "Saved" label sits left of the lock. No
  legend line.
- Wi-Fi and file transfer screens (Figma section 5, Wi-Fi errors 484:32563 / 32688 / 32879):
  - OPDS icon: the cloud (`assets/kaft/icons/cloud.svg`, `UIIcon::Cloud`, `icon_k_cloud`) replaces the globe
    on the File transfer OPDS row and the Library header's online action (designer comment on 421:887).
    `UIIcon::Globe` stays only for the remote side of the KOReader sync result.
  - Wi-Fi networks (`WifiSelectionActivity`): the title is "Wi-Fi", and the MAC address is a bottom bar
    (`contentArea()` ends above it). Connecting (manual join) shows the Wi-Fi icon, "Connecting" and the network name (message screen
    area above the MAC bar); the connection errors (failed, timed out) show the crossed-out Wi-Fi icon,
    "Connection failed" and the reason. With no networks (only the hidden-network row) the message
    "No networks found" fills the space and "Add hidden network..." sits alone at the bottom, with its
    divider above it (`onlyHiddenRow`, `bottomRowTop`). Scanning keeps its old text (no frame).
    The network count in the header uses `drawValueHeader` (16 SemiBold, secondary gray, 16 px from the edge).
  - Wi-Fi password / Enter network name: only the titles changed ("Wi-Fi password", "Enter network name")
    and the SSID screen passes "SSID" to `KeyboardEntryActivity::setHeaderValue`. The field, clear button
    and hint line belong to the keyboard screen itself.
  - File transfer running (`CrossPointWebServerActivity::renderServerRunningKaft`): network name at the
    right of the header, a 278 design px QR code, the URL in bold, the ".local" URL, and a two-line help
    text. Hotspot: "Connect your device to this Wi-Fi network", the name and a small Wi-Fi QR code, then
    "Open this URL in your browser", the ".local" URL, the IP and a second small QR code. No sub-header and
    no signal bars on Kaft. "Or http://" is capitalised. The header name uses `drawValueHeader`, which cuts
    a long value with an ellipsis so the title stays whole.
  - Calibre wireless (`CalibreConnectActivity::renderRunningKaft`): list rows (network name with the IP
    address on the right, "Setup" with four lines 22 design px apart, "Status"), with the transfer
    progress under Status. The setup steps use "1." numbering and curly quotes.
- Bottom tab bar (touch only): `src/components/NavTabBar.cpp`. The theme says
  whether there is a bar (`BaseTheme::navBarHeight`; Kaft returns 0, so Kaft
  has no tab bar; Settings > Browse files opens the file browser);
  screens report their tab with `Activity::navTab()`; list screens leave room
  with `UiListActivity::listBottomInset()`. Taps are hit-tested in
  `ActivityManager::loop` only while the last frame drew the bar. Home has no
  menu rows with the bar: Home is touch-only for reaching other tabs on this
  device. Plugins is a row in Settings (when plugins are on) and OPDS a row
  on Transfer (always), with or without the bar.
- Gray screen refreshes: Kaft's SDK fork keeps 16-level images off upstream's DU
  pass for small changes (`planGray16` in `EpdiyDriver.cpp`); every gray frame takes
  the tuned table, as before the December 2026 CrossPoint sync. DU drives only black
  and white, and on the 4 Plus the owner saw light grays go missing, ghosted text and
  patches of deeper black after it. The windowed gray refresh still uses DU; nothing
  in Kaft calls it.
- Quick frames (E-Ink 4 Plus): key presses take a little over half
  the time of a menu or a page turn (calculated). A few soft edge pixels keep their old tone and are drawn
  2 s later: `GfxRenderer::displayGrayFrame`, `settleSoftEdges()`, asked for by
  `ActivityManager::loop`, and `deferSlowPixels()` in `EpdiyDriver.cpp` (SDK). While typing, a key
  joins the frame that still draws the last one, not in night mode (`joinGray16Image()`, `EpdiyJoin.cpp`, SDK).
  See `docs/eink-refresh.md`.
- Plugging the cable in or out redraws the book page too, so the battery in its status bar follows right
  away (`EpubReaderActivity::onUsbStateChanged`). A full refresh that is due waits for the next page turn. Upstream
  waits for the next page turn, as we still do on X4 Pro pages with pictures.
- Even text after a menu closes (E-Ink 4 Plus): a frame drives pixels that stay black a little
  more, so text that was only dimmed came back heavier than text that was under the sheet. Over a book
  page, the frames of a menu, sheet or the control panel, and the one that closes it, leave those
  pixels alone: `GfxRenderer::markPageCovered` / `uncoverPage`, then `Draw::TunedHold` in
  `EpdiyDriver.cpp` (SDK). Not in night mode. Clearing and redrawing all text on closing gave
  an even page too, but the owner found the blink too strong (26 Dec).
- Edge swipes (owner, 26 Dec: "on all devices, swiping down from the top should always bring up the
  control panel, swiping up from the bottom return home"): `ActivityManager::loop` checks both before the
  screen sees the swipe, so they win over scrolling and over a sheet's pages. A swipe counts when it starts in
  the outer 14% of the height (`EDGE_SWIPE_TOP_BOTTOM_FRAC` in the SDK). The home swipe
  (`MappedInputManager::wasHomeSwipe`) also works on boards with a Home key, next to the key. In the Library
  the key and the swipe both close an open sheet or series; otherwise they go
  from Unread and Finished to Reading (owner, 31 Dec), where the swipe reaches the screen. Dragging a text selection is not a
  swipe home. In USB drive mode the swipe down does nothing, and
  the swipe up only works while the reader waits for a computer.
- Side swipes (owner, 30 Dec; asked for on X): on a book's page and on the Reading shelf (owner, 31 Dec;
  the other shelves scroll), a finger sliding up or down along the
  left third changes the brightness, along the right third the warmth, unless the auto warmth schedule
  sets it or the light is off. The light follows the finger in the control panel's steps, nothing is drawn, and the setting is
  saved when the finger is lifted (`util/SideSwipe.h`, `util/SideSwipeLight.*`). Swipes that start
  in the top or bottom edge stay edge swipes. On/off: Advanced settings > Side swipes (`sideSwipes`).
  The control panel's touch switch for books stops them in a book only.
- Welcome to Kaft (owner, 31 Dec; Figma 752:41197): `WelcomeActivity` lists the swipes, holds and taps that
  nothing on a screen shows. `ActivityManager::goHome` opens it once in place of the Library, on new
  readers and after the update that brought it. The button, Back on the first page, Home and the swipe
  up from the bottom close it for good (`welcomeSeen`); falling asleep does not. Rows follow the reader: no side swipes without a light or
  when they are off, only the left side without a warm light, and "Tap the top of a page" with Tap targets on Menu on top.
  Rows that don't fit (large Scale) go over pages with a Next button. Its gray numbers are `UIIcon::Step1` to `Step5`.
- One overlay at a time: the control panel only opens through
  `ActivityManager::openControlPanel()`. The reader puts the clean page back
  (`hideOverlay`) and repaints its sheet from the page snapshot afterwards
  (`restoreOverlay`), so neither step renders the page again; only inverting
  the colors in between does. Screens with an `OptionPopup` sheet need nothing:
  `drawUnderSheet` draws them without the sheet, with the display held
  (`GfxRenderer::holdDisplay`). The same step runs when a sheet opens from a
  sheet, so the first one never shows behind the second. The text selection
  toolbar is left out under the panel too. Each switch is one refresh.
- Control panel (Figma "Frontlight panel"): a theme hook
  (`BaseTheme::hasControlCenter`, `layoutControlCenter`, `drawControlCenter`),
  so only Kaft draws it (`kaft/KaftControlCenter.cpp`); other themes keep the
  FreeInkUI sheet. `FrontlightPanelActivity` registers the hit rects and runs
  the actions. The zzz tile sets `deviceSleepRequested` (main.cpp loop sleeps).
  A -/+ tap is one fast refresh. So that the old digits do not blink back
  during it, the SDK turns black pixels straight into the light gray behind
  them (`pullBlackToGray` in `EpdiyDriver.cpp`, see `docs/gray16-tuning.md`).
  The warmth button toggles 0% and the last warm value. Everything below the
  panel is dimmed with sparse black dots, one panel pixel in 4
  (`GfxRenderer::veilDots`, on every board, also without gray UI; the owner's dot-pattern test of 20 Dec: pure black
  and white, so no gray pass for the dim; it was a 20% `veilGray`). With inverted
  colors black dots would show white and lighten, so there it dims toward black: one
  pixel in 4 stays, the rest turn to paper (Figma overlay/primary, 75% at night).
  The panel has 3 square tiles (sleep device, invert colors, Bluetooth; the
  Bluetooth tile only when compiled in): refresh, orientation and the touch
  reader controls tile of the generic sheet are left out on Kaft. An off tile's icon is black, as in the
  reader menu (owner's pick, 28 Dec): the plate alone, light or black, tells off from on.
  Auto warmth on (and able to run: `autowarmth::target() >= 0`, so warm light and a synced clock):
  the warmth row is drawn disabled, as in Figma 269:61240. The label reads "Auto warmth", the fill is
  fill/track (#acaaa7, gray level 5, a local constant: `KaftShade::TRACK` is the lighter #c4c2be), the
  minus and plus are icon/tertiary, and the button shows the auto warmth icon on the light plate. Label
  and value are text/secondary on both sides of the fill, where Figma has text/primary: black made the
  row look switched on (owner's feedback, 29 Dec). In four tones the fill is dark, with paper text on it.
  The row has no hit rects, so touch does nothing; buttons never touched warmth. It shows the live
  warmth, which the schedule moves.
  Tinting the text also lightens what is under it, so the fill and the plate are drawn darker first
  (`disabledTrack`). Icons: the warmth button is now the sun (`warmth.svg`
  was the thermometer), `auto-warmth.svg` is new (`icon_cc_autoWarmth`).
  Sleep now
  goes through `enterDeepSleep` / `ActivityManager::goToSleep` from main's loop.
- Minimum touch height: every tappable button or control is at least 40
  design px tall (80 physical, 53 logical). One metric,
  `KaftMetrics::MIN_TOUCH_HEIGHT` -> `ThemeMetrics::minTouchHeight` (0 = no
  rule for the other themes). Sites read it through `UITheme::touchHeight()` or
  `uiThemeTokens` (raises `minTouchSize` and `rowHeight`, which feed FreeInkUI
  buttons and hit rects): header back/action boxes, tab bars, OPDS page bar,
  slider-dialog [-] [+] [Confirm] and the option picker pills. List rows, home menu rows (48 design px) and
  keyboard keys (42) are already taller.
- Option picker (Figma "Settings - option picker"): a theme hook
  (`BaseTheme::hasOptionPicker`, `layoutOptionPicker`, `drawOptionPicker`;
  Kaft in `kaft/KaftOptionPicker.cpp`). `OptionPopup` keeps input, scrolling
  and hit rects, so every picker and `ConfirmationActivity` gets the bottom
  sheet; other themes keep the FreeInkUI dialog. The dark pill is the current
  value; the button cursor is a 2 px outline around a pill (hidden until a button is
  pressed). A finger press draws nothing: the outline cost a second refresh
  on every tap. Pills are 40
  design px tall (310x40, label centred). There is no Cancel row, also not in `ConfirmationActivity`,
  Forget network and Plugin hub (Install / Hide): tap outside
  the sheet, press Back, or swipe down to dismiss. A swipe down scrolls back
  a page when the list is scrolled down, and closes the sheet when it is at
  the top (`OptionPopup::handleInput`). The dim above the sheet
  (`veilDots`, one pixel in 4; also the reader menu's `kaftReaderVeil`) is applied once per show and again only when the host cleared the page
  (`GfxRenderer::clearCount`). Fonts: Allo 18 bold title, 12 gray subtitle, 15
  body, 15 bold pills (Medium is drawn Bold). Delete and Forget options get a
  trash icon before the label, matched by their translated label. The Wi-Fi save and forget prompts use this
  sheet too (title, network name as subtitle, question); closing it without a
  choice counts as No, or keeps the network.
- The Metalio build has no Noto Sans. Its built-in reading font is Allo,
  loaded from the same flash bytes as the UI font (`loadBundledReaderTtf` in
  `src/SdCardFontSystem.cpp`) and shown as "Allo" in the font list. A font
  from the card still takes its place. Flash is about 79% full.
- Dictionary definitions are set like the open book (owner's request, 29 Dec): reading font, size, line
  height, word and letter spacing, indentation, alignment, hyphenation, focus reading and screen margin
  (`DictionaryDefinitionActivity::Text::Book`). The margin is never narrower than on other pages.
  Plain-text dictionaries go through the same layout; a text over 16 KB, or one there is no memory for,
  falls back to a simple wrap with the font, size, line height and margin only. Book descriptions,
  clippings and plugin texts share the screen but keep the UI body font (`DICT_TEXT_FONT_ID` in
  `src/util/DictHtmlPages.h`).
  Several entries for one word follow each other after an empty line. An entry's headword is only shown,
  in place of that line, where it differs from the title bar or the one above (`Dictionary::lookup`).
- Tap targets (reader menu > Advanced settings > Page turning):
  four touch layouts, Columns, Rows, Menu on top and Menu in the middle.
  `ReaderUtils::tapZoneAt` maps a tap to previous, menu or next;
  `TapTargetsActivity` is the picker.
- Reader menu (Figma "Reader menu"): the only menu on the Metalio build.
  The old List/Toolbar menu style, its setting and the full-screen list menu
  (`EpubReaderMenuActivity` was a list screen; only its action enum remains)
  are removed. The main sheet
  tiles and sub-sheets are in `ReaderToolbarUi` and `kaft/KaftReaderMenu.cpp`.
  Rule (owner): a sheet whose changes you need to see on the page shows the
  live book; every other sheet gets the header band and the dim. So the pickers
  that change how the page looks (font, font size, font weight, orientation,
  line height, word and letter spacing, text alignment, screen margin), the Font sheet itself
  (Font, Font size, Font weight, Word spacing, Letter spacing, Focus reading), Spacing &
  layout and Advanced settings are sheets over the live book
  (`Sheet::overPage`, `EpubReaderActivity::isTextSheet`); the Status bar
  screens are a full-screen panel with the real status bar as their preview.
  The live sheets have
  no header band and no dim: the book stays fully visible above the sheet, so
  each change is seen on the real page. Every sub-sheet, live or dimmed, is at
  most 60% of the screen height in portrait, 80% in landscape
  (`ReaderToolbarUi::kMaxSheetPercent*`, `rowBudget`/`rowHeight`); a dimmed
  sheet also stays below the header band (`bandRowBudget`). Rows that don't
  fit, counted by their real height, go to the next page with the pager,
  never a scroll. The pager is the sheet's bottom row in portrait; in landscape
  it sits at the right of the title row and takes no height
  (`ReaderToolbarUi::pagerInTitleRow`, `kaftReaderCompactPagerRect`: 40 px
  chevron targets, 4 px to the text, 8 px to the edge). Rows spread evenly over
  the fewest pages (`pagedRows` in `EpubReaderActivity::buildMenuSheet` finds
  the lowest page height that still needs no more pages). The main menu and More
  actions don't page. Pickers open on their choice's page.
  A row inside a sheet that opens another sheet and has no value of its own shows
  how many rows that sheet has now ("5 options", `STR_N_OPTIONS`/`STR_ONE_OPTION`):
  today Page turning in Advanced settings. Main menu tiles don't get it (owner).
  The count comes from the row list the sheet builds (`pageTurningRows`), so
  hidden rows aren't counted.
  Font > Font (the family picker) is one of them: a radio list of the built-in font (Kaft
  mark) and the SD families, "Variable" when the font file has an `fvar` table
  (`SdCardFontFamilyInfo::variable`, read at scan). A tap re-lays out the book.
  Auto page turn (in Advanced settings > Page turning) is a segmented control.
  Advanced settings has Dictionary (a radio list of the
  scanned folders, read once when the sheet opens) and Status bar (first row, value "Customize"), then Page
  turning (Tap targets, Next/Previous page gestures and Auto page turn), with its option
  sheets, then Side swipes (only with touch and a light). Pictures always show, and a held button or tap turns one page (owner, 27 Dec 2026). The buttons act everywhere, so their mapping lives in Settings >
  Controls > Button mapping (see below). Haptic feedback lives
  in Settings > Controls > Haptic feedback (it applies everywhere), not in the
  reader menu. More actions holds only the three
  action tiles. The main menu, Navigation, Go to %, More actions, Dictionary,
  Page turning and its sheets (incl. Auto page turn) use the main menu's look
  (header band, dimmed book), with the same height cap as the live sheets.
  A child row (`Item::child`: Publisher fonts under Embedded style, Chapter
  markers under the Book progress bar) has a 24 px arrow icon and its label and
  description at x = 52. A segmented control block is 16 px all round (Figma
  261:55399, `SEGMENT_PAD`; 16 px gap above its caption). A sheet header's value
  (e.g. "+20%", "14pt") is Figma heading: Allo 16/21 SemiBold in #5c5b59
  (`UI_HEADING_FONT_ID`, wght 600, drawn in `kaftReaderSubHeader`). Status bar is a full-screen panel
  (`Sheet::fullScreen`, `bottomReserve`): status row, back header and rows on an
  opaque page, stopping above the reader's real status bar, which stays visible
  as a live preview. Each change re-lays out the book and the panel's bottom
  edge follows the new bar height; its option screens (book progress, progress
  bar with chapter markers and thickness, title, clock) are radio lists.
  Book progress shows one value: Pages or Percentage segments on top, then Hide, Chapter or Book.
  Page numbers carry no "~"; the Book row says they might be estimated.
  Each text setting opens its own sheet over the book instead of a scrolling
  pop-up: segmented controls (Font weight, Reading orientation with icons,
  Line height 1 to 7, Word spacing -2 to +4 with 0 as normal, Letter spacing), sliders
  with static min/max labels and the value in the header (Font size; Screen margin 1 to 8, which stores 5 to 40), a radio list
  (Text alignment, default Left: it only replaces justified text, and in right-to-left text that is the
  right side; lines the book centers or sets right stay). Paragraph indentation and Publisher fonts are toggles (the parser keeps CrossPoint's
  "headings and accents" mode, which no setting reaches; a reader that had it starts with the toggle off); an old
  indentation of any width loads as on, 5 spaces (`util/ParagraphIndentMigration.h`). A choice
  applies live and the sheet stays open. Publisher fonts is hidden while
  Embedded style is off (its saved value is kept). Rows can carry a
  description line (`Item::detail`, up to 3 lines). The menu's small text
  uses a 14 px Allo face (`UI_SMALL_FONT_ID`: one more FreeType face over the
  shared Allo data, glyph cache budget 32 KB per style, in PSRAM). Row values
  on the sheets are Allo Medium 15 px in the secondary gray
  (`UI_VALUE_FONT_ID`), the same as Settings rows; labels stay SemiBold.
  Tile labels are 14 px at the weight of a list row's label (wght 700,
  `UI_TILE_FONT_ID`, one more FreeType face), the owner's choice; they were
  Medium (500). A tile's second line (Navigation's position, the font name)
  has the same weight in the secondary gray, and so does Enabled/Disabled on
  the control panel's tiles, which match the menu's.
  With a sheet open, a live re-layout pushes page and sheet in one refresh
  (with pictures in night mode, the page shows first).
  Go to % is a sheet with a number field and a numeric keypad (Figma 244:15953 empty,
  460:76993 filled; `Kind::NumberField` and `Kind::Keypad` in `ReaderToolbarUi`, drawn by
  `kaftReaderNumberField` / `kaftReaderKeypad`; the typed value is `goToPercentDraft`, -1 = empty).
  It opens empty and its header value is the current position. Digits append up to 100,
  backspace (only with digits) removes one, the clear icon (`assets/kaft/icons/clear.svg`)
  empties the field, Confirm does nothing while it is empty. A tapped digit or backspace key is drawn
  inverted in the frame that shows the new number, like the keyboard, and released after
  600 ms without taps (`goToPercentFlash`, `kaftReaderKeypad`'s `pressed`). In landscape it is a full screen on every
  size (owner's pick): header under the status row, keypad at the foot, the field centred between them. A board without
  touch uses the slider screen  (`EpubReaderPercentSelectionActivity`). The button cursor skips both blocks. Chapters is a full screen whose X closes
  the menu and returns to the book. Its entry holding the current page (the
  same `currentTocIndex` as the Navigation row) shows "You are here" in the
  row's value slot (Figma 244:15893, `EpubReaderChapterSelectionActivity::
  refreshTocWindow`), in Allo Medium like Figma (`UI_VALUE_FONT_ID`, 15 px
  wght 500, one more FreeType face like `UI_SMALL_FONT_ID`, through
  `ThemedRowOptions::valueMedium`), and the list opens on that
  entry. Navigation turns pages when its rows do not fit, as every other sheet. In landscape a tile label is one line
  with an ellipsis when the tile has a second line ("Navigati..." over the %). A label never breaks inside a word: a
  line that is too wide ends in an ellipsis (`tileLabelLines`). Sliders (Font size, Screen margin) are 16 px from the sides and
  12 px above and below, then a divider unless it is the last item, flush to the sheet foot (Figma
  255:41841, 261:54866). The Font sheet's first row and the family picker are
  titled "Font family" (`STR_READER_FONT_FAMILY`); the tile and sheet stay
  "Font". The control panel opened from the menu header (sun) or by a swipe
  hides the sheet and brings it back (see "One overlay at a time"). Save clipping and Dictionary lookup left
  the menu and return after text selection. The menu draws its own header band,
  not the shared Kaft header, so shared header changes do not reach it (known
  debt). Leaf actions still dispatch through `EpubReaderMenuActivity::MenuAction`
  and `onReaderMenuConfirm`; keep that code.
- Reader full screens (Figma Bookmarks 473:17814, Clippings 488:35540, Page as QR 473:19052, End of book
  479:24354 / 479:24390 / 479:24426, Sync: progress found 484:30359, Landscape reader menu 488:34333):
  - Bookmarks and Clippings (`EpubReaderBookmarksActivity`, `EpubReaderClippingListActivity`) draw the
    Kaft header and themed rows through `prepareThemedRows` / `drawRows`: bookmark or note icon
    (`UIIcon::Bookmark`, `UIIcon::Clipping`; `assets/kaft/icons/bookmarks.svg` was replaced by the current
    Figma artwork, `clippings.svg` is new), bold excerpt or chapter, one description line that truncates
    ("8%, 11/11, 1. The pier"; the separators were " - "). Rename uses the keyboard screen titled
    "Rename bookmark" (`STR_RENAME_BOOKMARK`). The bookmark title is no longer drawn by hand.
    Holding a bookmark opens a sheet with Rename and Delete; Rename starts with the excerpt when it has no name.
    A tap on a clipping goes straight to its passage; one saved without a place in the book opens as text.
  - Page as QR (`QrDisplayActivity`): title "Page as QR", the code centred between the header divider and
    the bottom, 25 design px from the sides (Kaft only; other themes keep the old layout).
  - End of book (`EndOfBookOptions::renderKaft`): status row, the finished mark with "Finished reading" and
    "On to the next one!" (`drawEmptyState`, `EmptyIcon::Finished`), the book's rating (the stars of Book
    details; with buttons they come after Home), up to three of the next books in the
    folder as 2:3 covers with their name under them (a dashed slot for a missing one), and the Library's
    bottom band with one "Home" button. With no next book the mark is centred and only Home shows; the
    screen now always has the menu on Kaft (`menuActive`). A tap on a cover opens that book. Covers use
    the Library grid's thumbs (same size, `util/BookThumbs`, shared with `LibraryListActivity`): the screen
    shows first with gray for any missing one and "Making covers" in the status line, then
    `ReaderActivity::makeEndOfBookCover` makes one per quiet loop pass and the screen redraws once. Landscape shows only the message
    and Home. Titles and authors come from the Library index (`util/BookNames.h`; the file name for a book it does not
    hold). Finished and hidden books are left out (`NextBookFinder`). The screen uses the smooth grays
    (`ReaderActivity::wantsGrayFrame`); going back into the book cleans them off.
  - A word without a definition (`NoDefinitionPage.h`) has its own page, the word as title and "No definition", instead
    of a pop-up; Back returns to the page or to the definition it was looked up in.
  - Sync progress found (`KOReaderSyncActivity::drawKaftResult`, `kaftSyncBlock` in `KaftList.cpp`): two
    blocks (remote, titled with the other device's name when it sent one, then local), each with an icon
    (`UIIcon::Globe`, `UIIcon::Device`), chapter, page and overall percent lines, and a secondary
    "Use the other device’s place" / "Keep this device’s place" button under the text. The buttons are the tap
    targets. "Progress found" lost its "!", "Remote:" and "Local:" became "Other device" and "This device".
  - Landscape main menu (`ReaderToolbarUi::buildSheet`): the six tiles sit in one row (`tilesPerRow`), the
    sheet is 121 design px high; sub-sheets keep three across.
  - Pager in the title row in landscape, and Spacing & layout and Advanced settings as live, undimmed
    sheets (Figma comments on 421:1055, 421:835, 421:837) were checked against the code and are complete:
    `isTextSheet` covers both, `pagerInTitleRow` / `kaftReaderCompactPagerRect` place the pager.
- Keyboard (Figma "Keyboard"): a theme hook (`BaseTheme::hasKeyboard`,
  `keyboardPanelHeight`, `drawKeyboard`; Kaft in `kaft/KaftKeyboard.cpp`).
  `KeyboardEntryActivity` keeps the layouts, selection and input. Key labels
  use Allo Medium at 20 px (`UI_KEY_FONT_ID`). Panels on the bottom edge are
  placed with `UITheme::getBottomDock()`. A tapped key is drawn pressed through
  `KeyboardDrawSpec::flashValue` in the same frame as its letter, and cleared after
  `FLASH_IDLE_MS` without taps. `I2cBusLock` raises the holder's priority during
  I2C transfers so taps still register during an e-ink refresh.
  The text field (Figma "Rename file"): `KeyboardEntryActivity::kaftField()` holds the
  geometry (48 design px box 16 below the header and 16 in from the sides, where Figma has 32
  (owner, 28 Dec); text 14 in,
  40 px clear button 4 in from the top right) and both drawing (`drawKaftField`) and tap
  hit testing (`kaftCursorFromPoint`) use it. The theme draws through `drawTextField`
  (2 px ink border, radius 8), `drawTextFieldClear` (the `clear` icon, Figma 460:78162) and
  `drawKeyboardHint` (Allo Regular 14, secondary gray, centred in the 50 design px band
  above the keys; shown on the English letter layer). The text is one line in Allo Medium
  20 (`UI_KEY_FONT_ID`, Bold style), scrolled so the caret stays in view; the caret is 2 x 28.
  Password fields have a Show password checkbox row under the box (40 high, 8 below, tap
  anywhere on it; `drawTextFieldCheckbox`; Kaft for KOReader has the same row). It is left out
  where the keys leave no room, as in landscape on the X4 Pro. The old tips list is not drawn
  on Kaft; the button-user cursor hints sit under the box or that row. Other themes keep their underline field.
- Settings cleanup: Settings no longer lists what the reader menu or control
  panel owns. The text settings, Reading orientation, Tap targets and Invert
  colors rows are hidden on the device (`showOnDevice` in
  `src/activities/settings/SettingsActivity.cpp`); they stay in the shared list
  (`src/SettingsList.cpp`) because that list also drives loading, saving and
  the web settings page, so every saved value keeps working. Removed
  completely: Manage fonts and font download, `TextSettingsActivity`, the
  front-button remap, the reader menu style and "Show reader menu" settings,
  `HomeActivity` (`ActivityManager::goHome` opens the Library) and
  the list reader menu. Old settings files still load: unknown keys are
  ignored. The Reader section is gone from Settings: all its rows were
  hidden on the device, and the last visible one, Clear reading cache, moved to
  System (`SettingsSection::General`). Settings now has Library, Display,
  Controls and System, with Wi-Fi, Bluetooth, Progress sync and Plugins as rows of their own. Browse files is the first row of Settings
  (see "Settings screens" below) and the only way into the file browser on touch. It opens the file browser as a child of
  Settings (`closeToCaller`), so Back at the root returns to Settings. The
  header draws the Figma back box at x=8 and the title from x=52
  (`drawBackBox` in `kaft/KaftHeader.cpp`); a tap on the box is a Back press.
  The Status bar settings screen (`StatusBarSettingsActivity`) is removed; those
  settings stay in the shared list and on the web page, and move into the reader
  menu's Advanced settings. Hidden on the device but still saved and on the web page
  (`SettingInfo::withDeviceHidden`): text settings, orientation, tap targets,
  invert colors, dictionary choice, save vocabulary lookups,
  vibration and intensity, and the page-turn controls (tilt, side button layout and shortcuts, next/previous page gestures, touch
  reader controls, footnote back on the power button), which are moving into
  the reader menu; on other boards front-button follow orientation, back to
  file browser and the Picco slide switch. Kept: web font upload and delete
  (`FontInstaller`). Not handled: other boards. Without PSRAM `goHome` still
  opens the Library (no menu Home), and the reader menu is always the sheet
  (it needs a screen-sized buffer); a saved "Show reader menu: Off" now behaves
  as Tap. Kaft is only supported on the Metalio and, as an experiment, the X4 Pro.

### Text selection, definitions and links (Figma "Reader: hold a word", "Dictionary: hold a word in a definition", "Links and footnotes")

- Holding a word opens `ClipSelectionActivity`. With a theme that returns true from `hasSelectionToolbar()`
  (Kaft) it draws the designed chrome through hooks on `BaseTheme`; other themes keep the old pop-up. The
  hooks are implemented at the end of `kaft/KaftReaderMenu.cpp` (`KaftTheme::drawSelectionToolbar`,
  `selectionToolbarTile`, `drawSelectionTeardrop`, `drawSelectionFill`).
- Toolbar: a 131 px (portrait) / 122 px (landscape) bar of three tiles, 16 px padding, 8 px apart, the
  reader menu's tile look (`kaftReaderTile`, now with an `enabled` flag: disabled tiles draw icon and label
  in the tertiary gray). Tiles are always Look up, Add clipping, Add bookmark. Add bookmark never
  removes one: on a page that has a bookmark it changes nothing. Look up is disabled without a
  dictionary or when more than one word is selected (by touch, a word hyphenated over two lines on one
  page is selected whole and counts as one); in a definition only Look up works. A tap on a disabled
  tile does nothing. The bar sits at the bottom, over the status bar; when the selection reaches down to it
  the bar moves to the top, and the reader's status bar is drawn (`setStatusBar`). A tap in the bar's gaps
  keeps the selection; a tap on the page outside the selection cancels and vibrates
  like other taps, as does a tap that picks a word.
- Handles are 40 px teardrops (`ClipSelectionActivity::handleRect`): the start handle above-left of the
  first word, the end handle below-right of the last, the square corner touching the word. Near a
  side of the page, where a handle does not fit, it is mirrored (`handleLeftOfCorner`). Handles and toolbar hide
  while a handle is dragged.
- Highlight: one fill per text row, the 30% overlay (`veilGray`, a gray frame; `wantsGrayFrame` is on unless
  the page has pictures, which keep the dither). No outline on the button cursor (Figma "choosing a word with
  buttons"). The reader's own clip highlight and "hold a highlight to remove it" are unchanged.
- A definition keeps its header while a word is selected (`setHeader`, from `DictionaryDefinitionActivity`).
- Links: `EpubReaderFootnoteSelectActivity` chooses a link on the page itself. In Kaft it follows Figma
  "Dictionary: choosing a word with buttons": a flat highlight on the chosen link and no bar. A tap on a link
  chooses it, a tap on the chosen link opens it, a tap elsewhere goes back. Confirm opens it too. The reader
  menu's Navigation sheet has no Footnotes row (owner's call): links are chosen on the page. Its Sync progress
  button (`kaftReaderButton`) is 40 high with 16 above and below, an 18 px icon, a 4 px gap and 14 px text (Figma 244:15238).
  String: `STR_ADD_CLIPPING`.

- On the Metalio Plus, HTTPS memory goes to PSRAM (`useS31PsramForTls`,
  `src/platform/S31TlsMemory.cpp`, called once in `setup()`). With it in
  internal RAM, Wi-Fi had too little left to send, and the Plugin Hub failed
  with a fetch error on a working connection.
  It covers everything that uses wolfSSL, protected books included.
- The Plugin Hub shows the loading screen while it fetches the list index, also
  after Retry (`PluginCatalogActivity::startBrowse`).

### Button mapping (Settings > Controls)

Figma "Button mapping" (node 308:68959; per-device screens 338:59519 Metalio 4 Plus and 338:59534
Xteink X4 Pro, device art in the "Devices" component 293:9696 / 293:9695). Code:
`ButtonMappingActivity` (`src/activities/settings/`). A device drawing with a
numbered badge by each button, then one row per button: 1 Shortcut,
2 Volume (the shared Side buttons layout), 3 Power, 4 Home. Shortcut, Power and Home list every action
that is set (press, double press, hold; press, double press for Power; "Ignore" is skipped), comma
separated, first word capitalised and the rest lower case, cut with "…" when too long. The
design's Home row shows "3"; it is built as 4 to match the badge on the drawing. On the X4 Pro the rows
follow its drawing: 1 Power, 2 Left, 3 Right, 4 Home. Left and Right are the one side-key setting shown
per key (left is up, right is down): each shows its page turn and menu direction ("Previous, up",
"Next, down"; "Up" / "Down" when the reader ignores the keys) and both open the same "Side buttons"
screen. Power stays a setting, as on the 4 Plus.
Under the drawing: "Press the button you want to change" / "Or tap one below" (owner's go from a mock,
27 Dec 2026, not in Figma). Boards without a drawing show a round button icon there
(`EmptyIcon::Button`, `empty-button.svg`, drawn for this) and their rows have no numbers.
On touch boards a press of a real button opens its row when it is let go, and does nothing else while
this screen is up: `MappedInputManager::pickButtons` is asked for on every loop pass and lapses by
itself, so options, the control panel and every other screen get normal buttons. Holding Power still
turns the device off, Power + Down still takes a screenshot, and the edge swipes and the header's back
arrow still work. Without touch the buttons move the selection, so there the screen is only the rows.
Other themes get the rows without art. Rows open `ButtonOptionsActivity` (one class, `Kind` Shortcut / Home / Volume / Power): Kaft list rows
(bold title, current value at the right, optional description) in the reader menu's style; a row with
choices opens `ButtonChoiceActivity`, a full screen of radio rows (checked on the current value, a tap
applies and returns; the list scrolls and opens with the current value in view), an on/off row flips on tap and shows On / Off. Shortcut and Home:
Press, Double press, Hold. Volume ("Volume buttons"): Side buttons (value in short form, sheet in full),
Orient side buttons (with a description). Power: Press, Double press
(where the board has it), Quick return from links (only while a power action is Links and footnotes) and a locked
"Hold: Power off" note. The Power button row is gone from the Controls root, so Controls holds Button mapping
and Vibration. The Home gestures row is gone from the
Controls root: the Home row here is the way in. The side keys are one shared setting, and the front
Previous/Next keys follow them, so there is one Volume row. Menus always use up/down on the side keys;
the layout only changes page turning in the reader, so "Disabled" shows as "Up/down" in the mapping row.
The drawing scales to the free space and the badges keep their size, at the same gap and the same
fraction of the drawing's height, so they follow the buttons; a 1 design px divider sits above the rows.
A tap on the header back button vibrates (`MappedInputManager::wasHeaderBackTap`, checked in
`ActivityManager::loop`), and so does holding a word in a book or a definition: one pulse, as for a tap
(owner, 27 Dec 2026). Art: `assets/kaft/icons/button-device.svg` (4 Plus) and
`button-device-x4pro.svg`, each with its badge positions in `KaftList.cpp` (`kDeviceArt`),
`badge-*.svg`, `device-badge-*.svg` (Figma exports, node ids in the design),
in the icon font.
Theme hook `BaseTheme::drawButtonDevice` (Kaft: `KaftList.cpp`) draws the art at
the design offsets, with less space around it to make room for the words; `ListRowSpec::muted` and `UiListActivity::rowTrailingIcon/rowMuted`
carry the locked "Hold" note row of the Power screen. The art sits above the rows, which end flush at the
bottom (above the bezel inset only) with no line under the last row (`ListRowSpec::divider`).

### Settings screens (Figma section 328:73153)

Root (`SettingsListActivity`, Figma "Settings"; the split of the old Connectivity section is the owner's pick): Browse
files, Plugins (Off, or the number of installed plugins, one `PluginLocations::scanPlugins()` per visit), Library, Wi-Fi,
Bluetooth (when compiled in: Off / On / the remote's name while connected), Progress sync (the user name), Display,
Controls, System ("Version " + `CROSSPOINT_VERSION` as its value, owner's pick): books first, then connections, then
the reader itself (owner, 30 Dec 2026). Each has a 24 px icon in the secondary gray
(`assets/kaft/icons/settings-*.svg`, `plugins.svg`, `advanced.svg`). Rows start right under the header. There is no Wi-Fi switch: these readers only turn Wi-Fi on while something needs it (owner's
pick; Kaft for KOReader shows one on readers that keep Wi-Fi on). Plugins (`PluginCatalogActivity`) has the on/off switch on
top and "Installed plugins" under it; off shows the switch only.

Sections (`SettingsActivity`): Kaft list rows (`drawThemedRowList`), values in label/medium
(`UiListActivity::rowValueMedium`), on/off settings as the Figma toggle (`ListRowSpec::toggle`,
drawn with the reader menu's `kaftReaderToggle`; a description runs under the toggle, full width). A
setting with choices opens `ButtonChoiceActivity` (radio rows), which now also takes runtime
labels. Rows that don't fit are reached by scrolling.
Kaft shows only the designed rows: a shared setting with no row here is logged, not shown (other
themes still list it at the end). Order:
- System: Language, Keyboard layouts, Show hidden files, Show file extensions, Clock ("5 options"),
  SD card firmware update, About, Clear reading cache; Check for updates is the button under the list
  (`BaseTheme::drawWideButton`; a list row on boards without touch).
- Display: Auto warmth, Scale (4 Plus and X4 Pro; the sizes read the same in every language), UI font, Show battery % (Always / Hidden in reader / Never: the stored
  `hideBatteryPercentage` values in the same order), Sleep screen, Time to sleep, Refresh frequency.
  The light always comes back on wake if it was on; there is no option. UI font opens a screen with
  Font, Size and Text weight.
- Sleep screen (`SleepScreenActivity`, one page, owner's pick): Book cover, Clock (only where the reader can wake
  itself, see "Sleep clock" below), Your own picture, Leave the page as it is (`COVER`, `CLOCK`, `CUSTOM`,
  `QUICK_RESUME`). The options of the chosen one sit under it, each with the child arrow in front and a line below, also
  the joined choices (owner, 29 Dec). Book cover: Tiled (the whole cover, with
  mirrored copies of it in the space left at the edges, Figma 648:18405), Fill (the default) or Fit (`sleepBookCoverSize`). Clock: Book cover in the
  digits (`sleepClockCover`, where `sleepclock::coverSupported()`) and Light or Dark (`sleepClockDark`). Your own
  picture: Choose picture (else `/sleep.bmp`, else a random picture from `/sleep` and `/.sleep`; picking a picture
  inside one of them keeps the random choice; BMP, JPG and PNG) and Fill or Fit (`sleepScreenCoverMode`). Choosing
  Your own picture with none on the card opens the picker. The mirrored copies are made in the finished image before the
  panel gets it (`lib/GfxRenderer/MirrorEdges.h`), so tiling adds no refresh. At boot and on every sleep
  `useKaftSleepScreens` moves other saved choices (dark, light, blank, transparent, cover + custom) to Book
  cover or Your own picture and turns the cover filter off; Book cover with no book open shows the
  designed sleep screen, as Dark did.
- Controls: Button mapping ("N options", one per button), Haptic feedback ("On touch, low"), which
  opens Vibrate and Intensity.
- Library: Show books as, Use book metadata, Books folder (`booksFolder`, default the whole card: the only folder the
  Library searches, `util/BooksFolder.h`), Hidden books (cover, title and author, like Library rows), Refresh library
  ("Tap to refresh"). Not on the device any more (still
  saved and on the web page): Hide new files in recent and Clear read books from recent list (the
  Kaft shelves ignore them) and Move finished books to read folder (it still moves finished books to
  `/read` when on; hidden until the owner decides).
- Picking a folder or file (`FileBrowserActivity`, Figma 679:29857): in a picker a tap on a folder's left part selects it
  and a tap on the triangle, behind a divider, opens it (`ListRowSpec::into`); where only files can be chosen the whole row
  opens it. With buttons, holding Confirm opens a folder.

Light steps (`src/util/LightSteps.h`): brightness has 17 levels, 0, 1, 2, 3, 5, 7, 10, 15, 20, then tens, in the panel, in
its slider and in side swipes. 0% is the light off (owner, 30 Dec): the lamp button brings back
the level from before the drag or swipe, or 1% after stepping down with the minus button. Where a slide switch
turns the light on and off, 1% stays the lowest. Warmth reads 0 to 10 and stores 0 to 100%.

Auto warmth (`src/util/AutoWarmth.*`, Display > Auto warmth): the frontlight warmth follows the local
clock. Day level from the reset hour to the start hour, a straight rise to the peak level at the peak
hour, the peak level until the reset hour (hours may wrap past midnight; whole hours, levels in 10%
steps). `autowarmth::tick()` runs from the main loop about once a minute; `bootWarmth()` gives
`Frontlight.begin` the scheduled warmth, so a wake shows no jump. It needs a clock set by a network
sync (`clockHasBeenSynced`) and the warm light (`FREEINK_CAP_WARMLIGHT`). A manual change in the
frontlight panel wins: when the live warmth differs from what the schedule last set, the schedule
pauses until the next of its three points (start, peak, reset), then takes over again. The panel
saves the warmth only when it was changed there, so the scheduled warmth never replaces the saved
one. Turning auto warmth off restores the saved warmth (`frontlightWarmth`,
`autowarmth::onSettingsChanged`). The schedule never writes the settings
file. Six new keys: `autoWarmthEnabled`, `autoWarmthDayLevel`, `autoWarmthStartHour`,
`autoWarmthPeakHour`, `autoWarmthPeakLevel`, `autoWarmthResetHour` (missing keys load their
defaults, so no settings version change).
Night mode at night shows its hours under its label ("22:00 to 06:00": from the peak hour to the reset hour).
The screen's header shows the live warmth ("4") at the right of the title, in the reader
sub-header's value style (`BaseTheme::drawValueHeader`, `KaftHeader.cpp`). It redraws when the
warmth changes while open; `onSettingsChanged` applies the schedule at once so a changed setting
needs one redraw.

Sub-screens without a Figma frame (designed in the same language, for the owner to review):
- Single choices are `ButtonChoiceActivity` radio screens: Language (every language in its own
  name), Time to sleep (1, 2, 5, 10, 15, 30, 60 min, Never, plus a saved time that is none of
  these), Clock > Time zone (the UTC offset as the row value, `setValues`), Daylight saving, Clock
  format. `LanguageSelectActivity` and `TimezonePickerActivity` are gone; `IntervalSelectionActivity`
  has no Settings caller any more.
- Clock > Date and time (`DateTimeActivity`, no Figma frame yet): Day, Month, Year, Hour and Minute
  rows, each a radio list. A choice writes the RTC at once as local time (`HalClock::setUtc`, which
  NTP sync now uses too; seconds reset to 0) and sets `clockHasBeenSynced`. The Clock row shows the
  date ("20 December 2026"), or "Not set". Years 2024-2045. The simulator has no `setUtc`, so there
  a choice only shows "Couldn’t set the clock".
- Lists use the designed rows, flush under the header (`setThemedListMargins`), with values in
  label/medium and on/off rows as toggles: Clock, Keyboard layouts, Button options. Long lists
  scroll, with the row that does not fit cut off at the bottom. Keyboard layouts can be any single language; only the
  last one that is on is locked. Sign-in, network and
  URL fields also offer English (`InputType` other than `Text`), and URL fields open on it. A radio screen opens with the
  cursor on the current choice.
- The Language list shows each language's English name as the row's value (a table in
  `src/util/LanguageNames.cpp`, not translated; Keyboard layouts uses it too; none for English and Orangutan). A new language needs a row
  there. Refresh frequency marks 15 pages "Default" (`openChoice`'s `defaultIndex`). Button options
  rows wrap their description in full, up to six lines (`rowSubtitleLines`).
- Languages whose own name Allo cannot draw sit at the bottom of the list under "Unsupported
  languages", by English name, muted and not selectable. This follows Allo's coverage:
  `scripts/gen_i18n.py` reads the cmap of `builtinFonts/allo/allo_ui.h` at build time and writes
  `LANGUAGE_NAME_IN_UI_FONT`, so after an Allo update (`scripts/update_allo.py`) that adds the
  letters, the language moves back by itself. With Allo 1.2.5: Arabic, Persian, Hebrew, Kazakh. The
  language in use always stays in the main list, even if Allo cannot draw its name. A UI font chosen
  from the card does not change the split.
- OPDS server fields: the "For Calibre, add /opds to your URL" hint is the URL row's description.
  A Kaft row with a description draws its value (or toggle) on the title line and the description
  under both.
- Each OPDS server field is saved when its keyboard is confirmed. There is no Save button, so the status
  line says "Server saved" (`OpdsSettingsActivity::saveServer`). From the first save on, the header shows
  the server's name instead of "Add server".
- Flow screens share one layout (`src/components/StatusMessage.*`): the header, then a title
  (heading, 16 px SemiBold) and a body (15 px) centred in the free space, a progress bar under them
  while working, and a wide button at the bottom where the screen asks to confirm (Check for
  updates: Update; SD card firmware update: Update). The button replaces
  the old confirm popups; Back cancels (`statusConfirmInput`). Result screens still close on a tap anywhere or Back. Used by
  `OtaUpdateActivity`, `SdFirmwareUpdateActivity`, `ClockSyncActivity` and
  `KOReaderAuthActivity`.
- Message screens (Figma "Error" frames, e.g. 484:33414): the same layout with a 96 design px icon in the
  tertiary gray above the title (18 SemiBold) and a line (14, secondary), centred under the header
  (or the whole screen when there is no header) and, optionally, a bottom band: a 310 x 40 solid
  button 16 px from the sides and bottom (`drawStrongButton`, the black plate). The icon draws
  through `drawEmptyState`, so the Library empty screens and these share one drawing; the icons are
  `assets/kaft/icons/empty-*.svg` (sd-card, image, error = x in a circle, wifi, wifi-failed, lock,
  sync, cloud, list, plugins, settings, crosspoint, usb, logo = the Kaft logo, install, clock; the
  last three are the 24 px components scaled up) and `BaseTheme::EmptyIcon`. On Kaft the progress
  bar under a message is the Library card's thick bar (8 px, rounded, gray track and black fill, 278 px
  wide, no percent label; `drawStatusProgress`). API in `src/components/StatusMessage.h`:
  `drawMessageScreen(renderer, icon, title, body, buttonLabel, withHeader)`, or
  `drawStatusMessage(..., reserveBelow, icon)` for the flow screens, then `statusConfirmInput` for
  the button. Without an icon (or off Kaft) the old heading-and-body layout is used. The message
  area ends at the top of the button band (was 16 px higher before). Done so far: No SD card
  (`FullScreenMessageActivity`, from `main.cpp`), Image that cannot be read (`BmpViewerActivity`),
  Book that fails to open (`EpubReaderActivity::showBuildError`), SD card firmware update
  (validating, confirm and complete: Kaft logo; updating: install) and failed, Check for updates:
  checking and complete (Kaft logo), updating (install), no update available / update
  failed, Sync clock: syncing and synced (clock), KOSync sign-in: signing in (CrossPoint), KOReader
  sync: no credentials (lock). While a firmware update is written, the progress is drawn at most once
  every 3 s and the writing waits for each frame (`UPDATE_PROGRESS_INTERVAL_MS`; why:
  `docs/eink-refresh.md`). While Check for updates downloads, it shows the size in MB with two
  decimals ("0.53 / 5.34 MB"). A found update is a page of its own (`OtaUpdateActivity::
  drawNewVersion`, Figma 747:38145): rows New version and Released (when the release has a
  date), then What’s new, which scrolls when it doesn't fit, above the button Download and install.
  The list comes from the "What's new" section of the GitHub release
  (`ReleaseJsonParser::readWhatsNew`; how to write it: README, "Making a release"). Titles on these screens have no trailing "...". The dropped dots
  (also "Downloading") are a Kaft change to shared translation files, so CrossPoint merges may
  conflict on those lines.
- Clear reading cache has no screen of its own: an action sheet over Settings (title, "You’ll lose your
  place in every book. Bookmarks and clippings stay.", a Clear button with the trash icon), then the status line: "Clearing cache"
  while it works, "Cache cleared" or "Couldn’t clear cache" after (`SettingsActivity::confirmClearCache`,
  `clearAllBookCaches` in `util/BookCacheUtils.cpp`).

- The clock is set on every Wi-Fi join, not only the first: `trustedtime::startSync()` asks for the
  time in the background and the main loop writes the answer to the clock chip (`takeSynced`,
  `HalClock::setUtc`). The Plus was minutes off because one sync had to last forever. Settings > Wi-Fi
  restarts the reader right after the join, so there it waits for the time first ("Setting the clock" in
  the status row, 8 s at most). Back on Settings with Wi-Fi off, the status row says "Network saved"
  for 3 s (Tim's choice, 26/12/2026; no Figma frame).
- Plus USB cable: the USB data lines go off once the charger has seen no power for 1.5 s, and back on as
  soon as it does (`updateUsbLines` in `lib/hal/HalGPIO.cpp`). With them always on, a USB-C computer gave
  an awake reader no power: no charging battery and no serial port until a sleep and wake.
- Plus Wi-Fi memory: a start-up scratch table in epdiy held 17 KB of the internal RAM Wi-Fi needs. The
  Plus build replaces that function (`src/platform/S31WaveformTrim.cpp`, `test/test_waveform_trim.py`).
- Plus processor speed: the prebuilt core checks the end of the stack with a CPU watchpoint, which CrossPoint
  measured as making plain code take about 1.7 times the cycles. The Plus build turns it off
  (`src/platform/S31StackWatchpoint.cpp` and two flags in `metalio_eink4_plus`, from CrossPoint #4938). The
  hardware stack guard and FreeRTOS's canary stay on. To undo it, remove the file and both flags.
- Clock > Sync clock now (Figma comment on "Clock synced"): with Wi-Fi already up, Kaft draws no screen.
  "Setting the clock" goes in the status row over the Clock screen while it syncs, then the screen
  closes and the row shows "Clock synced" for 3 s (`ClockSyncActivity`, `quiet`). No Wi-Fi and a failed
  sync stay message screens (wifi-failed and error icons). When Wi-Fi had to be joined first the sync
  tears Wi-Fi down by restarting, so that path still shows the old full-screen result. Back or a tap there opens
  the Clock screen again after the restart (`silentRestartToClockSettings`); a swipe home goes home.
- About (Figma "About, page 1"): the first row is the Kaft logo (`UIIcon::KaftMark`), "Kaft", the site
  "maxvoltar.com/kaft" as the value and the description "A CrossPoint fork redesigned from scratch."
  (`AboutActivity`, `STR_ABOUT_KAFT_DESC`). The other labels stay English on purpose.

File browser rows (Figma "SD card", "Examples"): icons per kind in the secondary gray (folder, book
for epub/xtc/txt/md, image, font for .ttf/.otf, any other file; `assets/kaft/icons/file-*.svg`) and
the extension in label/medium. Folder rows end in the 24 px Next triangle (`play.svg`) in
icon/tertiary (`UIIcon::NextTertiary`, drawn from the same mask, no new art). This covers the
Files tab and the firmware file picker, the only screens that browse folders. The picker looks like the
Files tab (Figma comment on "SD card update: pick a file"): the folder's name in the header and the
path as the breadcrumb bar at the bottom (`FileBrowserActivity::pathInBar` is no longer Books-only;
other themes keep the "Choose an update file (.bin)" title and the path line). Other themes keep
`UITheme::getFileIcon`.

### No XTC (owner's call)

Kaft does not open or list `.xtc` / `.xtch` books. The Kaft envs (`x4pro`, `metalio_eink4_plus`, the
simulator) set `-DKAFT_NO_XTC=1` in `platformio.ini` / `platformio.simulator.ini`; other envs are
unchanged. With it `FsHelpers::hasXtcExtension` is an inline constexpr false (`lib/FsHelpers/FsHelpers.h`),
so every XTC branch (reader dispatch in `ReaderActivity`, file browser and library listing, cover and
thumb making, sleep-screen cover, book progress, cache clearing, library builder) is dead code the
compiler drops, and nothing refers to `lib/Xtc`, `XtcReaderActivity` and
`XtcReaderChapterSelectionActivity` any more, so the linker leaves them out (about 1,700 lines of
source plus their vtables and strings). No upstream file is deleted. The XTC status bar setting is
not in the shared settings list (`SettingsList.cpp`); an old saved value is ignored. A recent-books
entry that is an XTC file is dropped like a deleted book (`RecentBooksStore::isMissing`). An .xtc
file on the card is left alone and does not show in Files or the Library. Cache folders named `xtc_*`
are still removed by Clear reading cache. Not measured here (no build): compare `pio run` sizes.

### Sync, OPDS and plugins (Figma section "6 · Sync, OPDS & plugins", errors in "8 · Errors")

- Progress sync settings (`KOReaderSettingsActivity`, Tim, 31 Dec): four rows at most. Signed out: Server, Username and
  Password, and at the bottom a black Sign in button under a gray Create account (Tim, 1 Jan 2027; without a name or
  password they ask for it). Signed in, with a black Sign out button at the bottom: the
  server with the account name (gray, not editable), Sync on sleep, Sync clippings (not with KOReader's server, which
  has no place for them), Advanced. Advanced: Match books by, Send book details.
  - Server is KOReader, CrossPoint Sync, NextBook or Custom, which asks for the address. The presets are
    `KOReaderServer` in `KOReaderCredentialStore` and `SERVER_NAMES` in the activity.
  - Signed in is a stored flag (`signedIn` in koreader.json), set when the server accepts the account and
    cleared by another username, password or address, also from the web page. Everything that syncs asks `isSignedIn()`.
    A file without the flag counts as signed in when it has a username and password.
  - Gone: Server type (`setServerUrl` picks it from the address; a type stored by an older version stays with its
    address), Sync behavior (always smart, so the "not synced yet" screen is gone too) and the custom headers.
  - After signing in the restart lands on Settings, not on Home.
- Finished marks and star ratings go to CrossPoint Sync (`src/sync/BookChanges`, Tim, 31 Dec): Mark as finished, reaching
  the end of a book, Mark as unread on a finished book, and a changed rating (noted on leaving End of book or Book details,
  not on every tap). They wait in `/.crosspoint/book_changes.json` (one entry per book, at most 50, dropped when the account
  changes) and go out with any sync, and with Sync on sleep also when the reader sleeps outside a book (at most five sleeps
  in a row without success, to spare the battery). Kept for any server but a plain KOSync one, sent only when the server
  offers the CrossPoint Sync extensions. Title and author go along when Send book details is on. Mark as unread sends `null`, so the server goes back to telling the status from the
  place in the book.
- NextBook (Tim, 1 Jan 2027: "Build the screens how you'd do it"): signed out, Progress sync shows only Server, and a black Pair with
  NextBook button. Pairing (`NextBookPairActivity`, requests in `src/sync/NextBookPairing`) shows a QR code and a code to type in
  NextBook's app, laid out like the plugin sign-in, then asks for the six-digit number the phone shows, on the Go to %
  keypad. Connected, expired, declined and no connection use the status page. Pairing turns Send book details on, and
  Progress sync shows the account name NextBook gives (`account` in koreader.json), not the random username, which signing out forgets.
  - NextBook takes finished marks, ratings and ISBNs, but no bookmarks or clippings, so the bookmarks check is skipped.
  - It is the only server whose certificate is checked (`lib/KOReaderSync/SyncServerTrust`, one built-in root, GTS Root
    R1). `-DWOLFSSL_ALT_CERT_CHAINS` is needed because its chain ends in a cross-signed copy of that root. If NextBook
    moves to another root, syncing stops until Kaft has it too.
- CrossPoint sign-in (`KOReaderAuthActivity`): success and account created use the CrossPoint icon,
  failures the lock icon (`drawStatusMessage(..., icon)`). Success says "Signed in".
- Sync result in the reader (`KOReaderSyncActivity`): "Sync failed" uses the sync icon and shows the reason as the line.
- Match books by (`STR_DOCUMENT_MATCHING`) starts on File contents (Binary), as in KOReader and Kaft for KOReader (CrossPoint: Filename), and is
  the first choice. Configs from before move to Binary once (`kaftBinaryDefault` in koreader.json); a later
  choice of Filename stays. When the server has nothing under the chosen id, the other id is asked too, also
  with Sync on sleep (`syncEngine::pull`), so progress saved before the change is found.
- OPDS servers (`OpdsServerListActivity`) open from the OPDS row under the Library's + (Add books), always as this list: a tap
  opens the catalog, holding a server edits it. The Kaft header has a "+" box (`BaseTheme::drawAddHeader`,
  `KaftHeader.cpp`, plain plus from `icon_cc_plus`) instead of an "Add server" row. Servers have the cloud
  icon; the two settings sit under a "Settings" heading, with the folder icon and a file icon, and show their
  current choice as the row value. Other themes keep the old rows.
- OPDS catalog (`OpdsBookBrowserActivity`): themed rows. Folders have the folder icon and a trailing
  triangle; books have the book icon and the author. After a download the catalog reloads into this same list.
- OPDS book page (`DetailsActivity::renderKaft`, when the spec shows a cover): cover 163 x 245, title,
  author, a two-line excerpt, then Details (opens the full description in `DictionaryDefinitionActivity`)
  and the download button. Availability and price lines are not drawn (the designer chose this page, 17 Dec).
- Plugin details (`DetailsActivity::renderKaftFacts`, Figma 509:40128, no cover): the plugin's name in the
  header, a list row per fact (`DetailsSpec::facts`: Author, Repository, Version), up to four lines of the
  description, then the same Details and Install buttons.
- Plugin sign-in (`PluginCatalogActivity::buildKaftAuthScreen`, Figma 509:40350): a 278 px QR, then the
  address, the code and "Waiting for authorization...". Not signed in (509:40545, 509:40710): the lock message
  screen "Not signed in yet", with a line saying to sign in on the web for web-only sign-in.
- Downloading (catalog and plugin hub): the install icon above the title, the bar under the text
  (`drawEmptyState` takes `reserveBelow` now, so `drawStatusMessage` keeps the bar's space with an icon too).
- OPDS page arrows (`buildPaginationBar`, Kaft): the list pager of the reader's sheets (`drawRowPager`: divider,
  chevrons, "Page x of y"); first and last page links are not shown.
- USB drive (`UsbDriveActivity::drawKaftMessage`, Figma 509:39182, 509:39270, 509:39413): message screens with
  the USB icon (`empty-usb.svg`, Figma usb 1:261), or the error icon when the drive fails. "USB drive
  connected" has a third line (`drawEmptyState`'s `lead`: 15 px, ink) between the title and the body.
  Starting USB drive marks the library index as out of date (`markLibraryIndexDirty`), so the Library looks
  for new, changed and removed books the next time it opens (right after the restart that ends USB drive).
- Control panel without Bluetooth: the two other tiles stretch to fill the row; they keep the height.
- Catalog errors (`CatalogActivity::buildStatusScreen`): one message screen for all catalog states: icon from
  `errorIconFor` (lock for credentials, cloud for feed and download failures, list for an empty catalog,
  Wi-Fi failed, plugins for the plugin hub install), title "Error", the reason, and a Retry button. An empty catalog
  is not an error: "Nothing here" is its title, without a reason, also in plugin catalogs. Only the
  button retries now (a tap elsewhere does nothing). Retry after a failed OPDS download downloads the same
  book again (`retryDownload`); after other failures it reloads the feed.
- Plugins picker (`PluginCatalogActivity`): themed rows with the plugin icon and a trailing triangle on rows
  that open something.
- Plugin read-me and the full OPDS description use the shared text viewer, which already draws the Kaft header.

### Status line (waiting states, step 1)

The black "Loading" pill from CrossPoint is gone on Kaft. A short message
shows in one quiet spot instead (proposal: `docs/proposals/waiting-states.md`,
patterns B and E).

- One component: `src/components/StatusLine.{h,cpp}` (`statusline::`). `set()`
  keeps a message for the next redraw (no refresh of its own); `show()` paints
  it now for work that blocks the main loop (clears the strip, draws, one fast
  refresh: on the E-Ink 4 Plus only the changed pixels move). Two tones:
  Working (secondary gray #5c5b59) and Note (primary). The text has the clock's weight. A note set with
  `NOTE_MS` (3 s) clears itself; on main UI screens the main loop then redraws
  so the clock comes back (`expiredSinceDrawn` in `src/main.cpp`).
- Main UI: the message replaces the clock in the centre of the header status
  row (`KaftTheme::drawHeaderStatusRow`, `statusLineSlot` in
  `src/components/themes/kaft/KaftStatusBar.cpp`). The slot is as wide as fits
  evenly between the battery with "100%" and the widest set of radio icons;
  longer text is cut with "…".
- Reader: above the first text line, in the top margin, without moving the
  text (`updateStatusLineSlot` and the end of `renderStatusBar` in
  `EpubReaderActivity.cpp`). UI 10 if it fits, else the small UI font. On the
  4 Plus the top margin is the 2 px glass inset plus the screen margin
  setting (5 to 40 logical px), so at the smallest margins neither font fits
  and the message takes the status bar's title lane (recorded by
  `KaftTheme::drawStatusBar`), or, with no status bar text row, a strip at the
  bottom edge. Notes in the reader are drawn into the page's own frame and
  leave with the next page turn, never with a refresh of their own.
- `show()` in the reader goes by what is on the screen: while that still has a
  header status row (the Library a book opens from, the reader menu or its
  chapter list), the message takes the clock's place there, in that screen's
  orientation (`headerRowDrawn`, `bookPageDrawn`). A first open (no cache yet) also keeps a
  copy of the screen under it, because loading the book lends the framebuffer.
- Chapter builds: "Preparing this chapter" at once when the build is known to
  be long, else after 1 s. The build lends the framebuffer and gets it back
  white, so the page is copied to PSRAM first (`takeBuildPageSnapshot`, 104 KB,
  freed after the build) and put back before the line is painted. The forced
  full refresh after the build message is gone.
- Bluetooth: "Connecting your remote" and the other link notes use the same
  reader slot (`readerNote`), whether or not the status bar shows a title.
  The string lost its "…": the status line uses no ellipsis.
- Wi-Fi: with a saved network, `WifiSelectionActivity` draws no screen while it
  finds and joins it; "Finding Wi-Fi" / "Connecting to Wi-Fi" goes over the
  screen below (`quietPhase`, `updateStatusLine`). The list, password, save
  prompt and errors are full screens as before. KOReader sync shows "Syncing"
  then "Synced" over the book page; the progress choice, upload prompt and
  failures stay full screens.
- Calibre wireless: while the server starts, "Connecting to Calibre" in the header's status line over an
  empty page, like "Starting hotspot"; a server that fails to start is a message screen (error icon,
  "Connection failed", "Go back and try again") (`CalibreConnectActivity::render`).
- Gone without a replacement: the bookmark toast (the folded corner shows),
  "Going to sleep" (the sleep screen shows), the clippings list's clear and
  pill, "Clipping saved" and "Clipping removed" (the highlight shows or goes).
- A framebuffer loan (chapter build, KOReader sync's progress mapping) hands
  the buffer back white while the gray levels stay; a strip painted then shows
  a blank screen with only gray edges (icons drawn in plain ink vanish). Sync
  keeps a PSRAM copy of the screen (`statusline::keepScreen`, from
  `launchKOReaderSync`); `show()` puts it back after a loan. Dropped when the
  sync draws a full screen or exits.
- Sync from the reader menu: the button reads "Syncing progress…" while it
  runs (`syncStartedFromMenu`), and the status line goes in the menu's header
  row.
- Restarts show "One moment" in the status line (`showRestartNote` in
  `src/main.cpp`).
- `drawPopup` stays only as a fallback: for the plain `BaseTheme` (boards
  without PSRAM) inside `statusline::show` and two reader spots
  (`showBuildPopup`, `showBuildError`), and in `statusline::show` when the
  theme returns no slot (does not happen on Kaft).
- Other themes (boards without PSRAM) keep the pill where `show()` is called
  and the full refresh after a build pill; reader notes and the Bluetooth note
  take the status bar title there. They lose the bookmark toast, "Going to
  sleep", the Wi-Fi connecting screen and the sync step screens like Kaft, and
  `set()` notes (Settings library refresh, OPDS save notes) show nothing.
- No waiting message anywhere ends in an ellipsis or says "Loading" (owner, 20 Dec 2026): the English
  copy was rewritten in reader words ("Getting the list", "Setting the clock", "Signing in") and the
  ellipsis removed from every language file. One exception: "Opening book…" (owner, 30 Dec 2026). The
  Kindle and Kobo version adds a percentage; this one doesn't know how far it is.
- Copy: "One moment" (restarts, setting a sleep cover) is the one generic
  message; nothing more specific is true there.
- Unused strings left in `english.yaml` (`STR_LOADING_POPUP`,
  `STR_BOOKMARK_ADDED`, ...) stay for CrossPoint merges; the generator reports
  them as unused.
- Screens with no design of their own wait with an empty page and the message in the header's status
  line: Wi-Fi scanning ("Finding Wi-Fi", `WifiSelectionActivity::updateStatusLine`), starting the hotspot
  ("Starting hotspot", `CrossPointWebServerActivity::render`) and catalog loading (OPDS, plugin hub;
  `CatalogActivity::syncStatusLine`, the state's message without its "...").
- Catalog downloads (OPDS books, plugins, the plugin hub) use the firmware update's layout in Kaft:
  "Downloading...", the item, a progress bar when the size is known, and Cancel in the bottom band
  (`CatalogActivity::buildStatusScreen`; the tap is read in `onDownloadProgress`). "Plugin hub installed" and
  a plugin's "Download complete" use the shared message screen with a Done button.
- A plugin list's notice (e.g. the hub's "Community plugins" warning) is a page, not a sheet:
  `ConfirmationActivity::showAsPage` draws a header and the message screen with the confirm button; Back
  declines. Other confirmations keep the sheet.
- Plugin catalog pages and the list picker use Kaft rows (`PluginCatalogActivity::rowIcon`,
  `rowTrailingIcon`, `browseEntry`): folders get the folder icon and a triangle, items keep their
  version or install status as the value.
- The OPDS book page fills its cover box with the cover, cropped to shape, so small catalog thumbnails
  are scaled up (`DetailsActivity::renderKaft`). "Delete server" in OPDS server settings asks first.
- End of book drops the big mark in landscape and where it does not fit above the covers, at a large Scale
  (`EmptyIcon::None` in `drawEmptyState`).
- A failed chapter build shows a Kaft status message screen
  (`drawStatusMessage`) instead of a pill.
- `GfxRenderer::grayLevelsCurrent()` tells the status line whether the panel
  still holds the recorded gray levels, so a painted strip keeps the rest of
  the screen's grays.

### Xteink X4 Pro

One codebase for both boards; see `X4PRO-NOTES.md` for the full write-up.

- Same physical size: each board's `uiScale` follows its pixel density
  (`BoardProfile::uiScale` and `pixelsPerInch` in the SDK's `BoardConfig.h`;
  4 Plus 1.5 at 297 PPI, X4 Pro 1.1 at 219 PPI). Kaft sizes are logical units
  at the 4 Plus's scale: `designToLogical()` is design px x 4/3 on every
  board (`KAFT_REFERENCE_UI_SCALE` in `src/components/MaskIcon.h`).
- Gray tokens per panel: Kaft's UI colours are named tokens (`KaftShade` in
  `src/components/KaftShade.h`, after Figma's UI tokens). On a 16-gray panel
  each token has the design's finer level (placeholder 1, divider 3, track 4,
  tertiary 6, secondary 10, strong 13); on a four-tone panel the nearest of
  Figma's "4 shades" (0, 5, 10, 15), except `ICON_TERTIARY` (see below). List row icons are icon/secondary, and
  icon/primary on a highlighted row; the missing-cover icons are
  icon/secondary (`drawRowIcon`, `kaftBookCover`). `CROSSPOINT_GRAY_UI_4TONE` (in
  `lib/hal/HalDisplay.h`, every reader with gray menus but the Plus) picks the set at build time. Figma's "Gray"
  collection has both sets as modes, "16 grays (Metalio)" and "4 grays (X4
  Pro)"; the UI tokens alias it. The "4 grays" mode shows the tokens' X4 Pro
  values. The panel itself rounds any other level (text edges, covers, veils)
  as 0-2 white, 3-7 light, 8-12 dark, 13-15 black (`displayGray4Frame`), so
  levels 1 and 2 show as white on the X4 Pro. Night frames in Figma set
  "4 shades" to its warm Dark mode. One token is asked for at draw time because
  inverted colors need another level: `KaftShade::placeholder()` (plates; level 4 on the
  Plus, as level 1 inverted is all but black). The second layer of icons (`ICON_TERTIARY`) is
  dark gray on the X4 Pro, where the light gray is too faint for small shapes (owner's feedback,
  27 Dec). Dividers were too until 29 Dec: the owner then picked the light gray of a calm redraw.
- Grays: the X4 Pro, Seeed Sticky, BOOX Picco, Metalio E-Ink 4 and EEGO A4 have four tones, the M5 Paper
  Mono three. Only the X4 Pro's are seen on a reader, see `docs/eink-refresh.md` (also for how to turn
  them off on one reader). Gray UI frames are on for them; each level
  (text edges included) goes to the nearest tone, flat (`displayGray4Frame` in
  `lib/GfxRenderer/GfxRenderer.cpp`). A change of up to 60% of
  the pixels (`kHeldChangedPercent`, measured by `grayChangePercent`) is a Held
  pass: it drives only pixels that change, so grays elsewhere do not blink (UC8179 and
  UC8279; not yet tried on a UC8279 reader). A
  larger change, a screen the driver does not know, a requested clean refresh, or a
  change of 10% or more once Held passes add up to 200% uses the panel's Direct gray waveform: clean,
  one full flash. The first gray frame after a start or sleep is a clean black and white
  refresh and then a Held pass. Without the memory for Held passes, a change in more
  than 25% of panel rows (`kDirectChangedRowsPercent`, `smallGray4Change`) is
  Direct, and a smaller one uses the overlay path (B/W base, then a gray pass),
  which takes every gray back to black. Scroll steps are marked
  (`markScrollFrame`) and are Direct frames on the X4 Pro. The Sticky, Picco and E-Ink 4 have no Direct: there a black and white
  refresh and a Held pass replace it, and scroll steps are Held. The EEGO A4 and the Paper Mono always take the
  overlay path (`CROSSPOINT_GRAY_UI_OVERLAY`). See `docs/eink-refresh.md`.
  Covers are dithered between the four
  tones (`recordBitmapGray`); UI never is. A light cover gets more contrast first, so that its
  letters do not fall apart into dots (`toneLightPicture`, `lib/GfxRenderer/PictureTone.cpp`, with the values to
  tune at the top; `test/picture_tone`; the Reading tab's kept covers get it in `shelfCover`). A dark cover gets
  none. `drawGrayImage` shrinks every cover by taking the mean of the pixels that land on one, instead of skipping
  some. Sleep covers and the cover in the sleep clock's digits are not toned. Book pages keep CrossPoint's own
  anti-aliased path, except while the reader menu sheet is open: then the page
  is drawn into the sheet's gray frame, so a setting change does not flash.
- Header: the bezel covers the top 9 panel rows, so the X4 Pro's
  `headerOffsetY` is 7 (SDK `BoardConfig.h`).
- Touch: the pressed state waits 400 ms on the four-tone readers (`MappedInputManager.cpp`). All but
  the X4 Pro had 90 ms before they got gray menus.
- Font size sheet: real points, 4 to 22 on every reader with a known density, `readerSizeSteps` / `readerSizeLabel` in
  `src/ReaderFontSizes.cpp`. Half points up to 16, whole points above (owner's request, 29 Dec: the step from 9 to 10
  was too big). The stored size is `fontSizeEighths`, eighths of the 150 DPI unit, because half a real point on the
  X4 Pro is 0.73 of that unit; `fontSize` in the settings file stays the nearest whole one for older firmware.
- Sleep clock (`src/util/SleepClock.cpp`, the Plus and the X4 Pro): the Clock sleep
  screen, hours above minutes, the same design as Kaft for KOReader's
  `ui/kaft/clockdigits.lua` (outlines, rounded corners and the 32/556 margin
  are a straight port), with strokes 10% thicker (`STROKE`, owner's pick, 26 Dec).
  On the X4 Pro the digits' edge pixels take the panel's two grays by how much of
  them the digit covers (`DigitRows`), so each update ends with a black-and-white
  refresh and a short gray pass. Book cover in the digits (owner's request, 27 Dec)
  goes the same way: the cover is dithered to the four tones, without the paper's own
  tone, inside the strokes (`coverRow`). It costs a read from the card every minute. The device sleeps
  with an ESP timer set for a second past the next minute (`armWake`). At boot,
  before anything else, `wakeIfDue` handles a timer wake: it reads the RTC,
  updates only the digits that changed (`showChanged`; a clean refresh of all
  four once an hour, against ghosting) and sleeps again, without loading
  settings, fonts or the card. The panel lost its memory, so the wake first
  gives it the digits on the glass, with `cleanupGrayscaleWithFrameBuffer`:
  the X4 Pro's panel drivers ignore `setGlassFrame`. The box of a changing digit
  goes to the opposite of the new frame first, then to the new frame, so it
  blinks once. Driven straight from the old digit, its strokes stayed visible and
  the new digit came out lighter than its neighbors (seen by the owner, 28 Dec). The
  hourly clean refresh shows the opposite too, then takes the same last two steps
  (`showAll`), so all digits get the same grays. Unchanged digits get no gray pass, or their grays would
  get lighter every minute. The state lives in RTC
  memory (`RTC_DATA_ATTR`): digits on the glass, style, 12-hour, orientation
  and the time zone rule. A power key press during that redraw restarts into
  a normal wake. The simulator draws the clock but does not wake.
- Sleep clock on the Plus: with Clock chosen the Plus deep sleeps instead of
  cutting its power (`HalPowerManager::sleepWithRailsOn`; other sleep screens
  still cut it). The screen and radio rails stay on between wakes: with them cut
  the chip reset itself and used more battery (38 against 17 mAh an hour,
  measured). A minute update gives EPDiy the digits on the glass, then drives
  every pixel in the box around the changed digits with the full GC16 table
  (`epdiyGc16AreaNextFrame` in the SDK's `EpdiyDriver.cpp`); driving only the
  changed pixels left outlines. The two pixels around that box get four pushes of
  the paper's own color with the box's last ones (`RimSteps`): without them a thin
  light line followed the box on the dark clock (seen on the reader, 29 Dec 2026;
  the fix is not seen on a reader yet). A wake draws in panel pixels (`PhysicalScope`),
  as bedtime does. Book cover in the digits: at bedtime the cover is cropped and
  scaled to the box of the four digits (`digitsArea`), its tones near the paper
  are moved away from it, and it is kept in
  `/.crosspoint/sleep-clock-cover.bin` (about 416 KB) for the wakes.

## Tools this needs

- PlatformIO Core 6.2 or newer (the commands below expect it at
  `~/.local/bin/pio`). Install it with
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

The `freeink-sdk` submodule points at the owner's fork, `maxvoltar/freeink-sdk`,
branch `kaft`, which carries Kaft's SDK fixes on top of upstream. Push SDK commits
to that fork before committing the new submodule pointer here.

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

After every update from the main project, change the date, version and commit
in the README table "How current it is with CrossPoint". `git log` shows the
newest upstream commit under the Kaft commits.

After that, update with `git pull --rebase upstream develop`. If a rebase
stops on a conflict, the likely files are `src/components/UITheme.cpp`,
`src/SettingsList.h`, `src/SettingsList.cpp`, `src/activities/ActivityManager.cpp`, and
`platformio.ini` (one line: `extra_configs`). Upstream changes to the deleted
themes (`src/components/themes/lyra/`, `src/components/themes/roundedraff/`,
`src/components/CoverGridHomeUi.*`) show up as "deleted by us" conflicts:
keep them deleted (`git rm` the file) unless the change also touches shared
code, which then needs carrying over by hand. The settings cleanup deleted
more files, which conflict the same way: `src/activities/home/HomeActivity.*`,
`src/activities/settings/TextSettingsActivity.*`,
`src/activities/settings/TextSettingsPreview.*`,
`src/activities/settings/FontDownloadActivity.*`,
`src/activities/settings/ButtonRemapActivity.*`, and (Settings redesign)
`src/activities/settings/LanguageSelectActivity.*` and
`src/activities/settings/TimezonePickerActivity.*`. Upstream edits to these
need carrying over by hand only if they touch shared code.

## Back up to GitHub

The GitHub copy is https://github.com/maxvoltar/kaft-crosspoint (remote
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

GitHub builds the same firmware on every push to `theme` ("Kaft build check",
`.github/workflows/kaft-ci.yml`) and keeps it as a workflow artifact for 7
days. CrossPoint's own `ci.yml` is left as upstream wrote it.

## Screen offset (edge insets)

Simulator only: `-DCROSSPOINT_SIM_ZERO_INSETS` (in `platformio.simulator.ini`) makes the default insets 0 on every side, so screenshots match Figma 1:1. A saved offset still overrides it. Device builds are unchanged.

The case of a device can hide a few panel pixels on each edge, and the panel
may sit off-centre in it. Kaft keeps those four numbers (top, right, bottom,
left; panel px, portrait frame) as a setting, so a reader can match them to
their own unit.

- `src/util/ScreenInsets.{h,cpp}`: `screeninsets::set({top,right,bottom,left})`
  clamps each value to 0..40 and applies it at once; `save()` writes it to
  settings (the screen steps with `set` and saves once, on exit, only if
  something changed). `current()` and `revision()` read the state (`revision()`
  has no caller yet: an open reader will need it). `applyFromSettings()` runs at
  boot. Call from the UI task; the caller redraws.
- It writes into `BoardConfig::ACTIVE.viewableInsets`, so
  `GfxRenderer::getOrientedViewableTRBL`, `UITheme::getContentArea` and every
  inset consumer follow. The SDK is not changed.
- Saved in `settings.json` as `"screenInsets": [top, right, bottom, left]`,
  only when different from the board profile. Applied in `main.cpp` right after
  `SETTINGS.loadFromFile()`.
- Reader layouts: the section cache stores the viewport width and height, which
  come from the insets, so a different size rebuilds the chapter on its own. A
  change that only moves the page (top 1 to 2 with bottom 2 to 1) needs no
  rebuild. A reader that is already open must reopen its section.
- Screen: Settings > Display > Screen offset (last row; its value is the insets in design px, "T: 1, B: 2.5, L: 0, R: 2", from `screeninsets::formatDesignPx`) opens
  `ScreenOffsetActivity` (Figma "Screen offset", 456:71080). Four pairs of arrows
  move each edge by 1 panel px per tap (`STEP` in the file; the readout is in panel
  px too), live; the area outside the insets is drawn ink. Done, Back or Confirm
  leave, and `onExit` saves once. The move, up and down arrows are exported from
  Figma into `assets/kaft/icons/` (icon font). Strings: `STR_SCREEN_OFFSET*`.
- Not following the insets yet: the reader status bar (measured from the glass
  edge on purpose, `KaftStatusBar.cpp`), the Kaft header (fixed `topPadding`),
  and `NavTabBar` (unused on Kaft).

## Run the desktop preview

```bash
CROSSPOINT_SIM_WINDOW_SCALE=0.75 ~/.local/bin/pio run -e simulator_metalio_eink4_plus -t run_simulator
```

- The window shows the 4 Plus screen (684 x 1216). `CROSSPOINT_SIM_WINDOW_SCALE`
  sets its size: 0.75 fits a laptop screen, 1 is full size.
- Click to tap. Esc is Back, Return is Confirm, H is the Home key.
- Books go in `fs_/books/`. `fs_/` is the pretend memory card; delete
  `fs_/.crosspoint/` to reset settings and caches.
- Gray screens show in gray, as on the device: 16 even levels, so the glass
  looks a little different. Refresh speed and touch feel do not show.
- Screenshots are exact panel pixels (684 x 1216, the right way up) at any
  window size, as BMP files:
  `CROSSPOINT_SIM_INPUT_SCRIPT='3000:SHOT:./shots/home.bmp;3500:QUIT'`
  before the command above. Make the folder first.
- The simulator is Kaft's copy,
  https://github.com/maxvoltar/crosspoint-simulator (branch `kaft-gray16`):
  CrossPoint's simulator plus 16-level gray frames, panel-pixel screenshots
  and a JPEG scale fix. It is pinned to a commit in
  `platformio.simulator.ini`. When CrossPoint's simulator moves on, merge it
  into that branch, push, and move the pin.
