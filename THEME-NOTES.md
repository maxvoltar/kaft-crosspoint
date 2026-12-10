# Theme notes

Working notes for Kaft: a CrossPoint fork for the Metalio E-Ink 4 Plus with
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
- Experiment: book pages with text smoothing on are drawn as one gray frame,
  as the menus are (`renderContents` in
  `src/activities/reader/EpubReaderActivity.cpp`). Delete that one block to undo.
  A picture's two gray planes are added to the same frame
  (`GfxRenderer::recordGrayPlanes`), so a picture page takes one refresh (two
  the first time, while the picture is decoded: placeholder, then picture). In
  night mode, pages with pictures still use the black and white base plus gray
  overlay.
- Fewer refreshes and shorter waits (trials, see
  `docs/proposals/performance-audit.md`): opening a book with text smoothing on
  (`ReaderActivity::create`) and returning to the Library
  (`ActivityManager::goHome`) use no clean flash; letting go of a light slider
  does not either (`FrontlightPanelActivity::loop`); the Plus build no longer
  waits 250 ms for USB serial at start, and the SDK reads touch once the
  controller has settled instead of blocking 300 ms.
- UI font size, 75–125% (Settings > Display > UI font size):
  `uiFontScale` in `src/CrossPointSettings.h`, applied in
  `src/SdCardFontSystem.cpp` (`rebuildScaledUiFonts`, `scaledUiPointSize`).
- Text weight, Normal to +3 (Settings > Display > UI text weight; for books,
  reader menu > Font > Weight): `uiTextWeight` and `readerTextWeight`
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
  Until the first estimate (8 KB of laid-out text), Kaft shows "…/…". Kaft's
  title sits against an empty side and is centred when both sides match.
  Books with more than 1000 contents entries get no segments. Kaft reserves
  the Medium bar's height for every thickness (`KaftTheme::statusBarReserve`),
  so changing it does not lay the book out again. The gap between the page area
  and the status bar is about 20 design px with Medium (as designed), 22 with
  Thin and 18 with Thick. Kaft draws the
  marks 1 design px (2 panel px) wide and skips marks closer than the bar is
  thick; the fill is ink (fill/strong) in gray frames and solid black on
  B/W pages. On B/W pages the track is a thin black line (never a dither),
  except on four-tone panels with text smoothing on: there the bar is black in
  the B/W page and its track is lightened in the smoothing pass
  (`fillRoundedOverlayGray`, `StatusBarExtras::overlayGrayTrack`). The
  reader's bar is measured from the glass edge, not the board's bottom inset, like the tab bar; the page text
  area is unchanged, so section caches stay valid.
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

- Boot, sleep and crash screens: `drawStatusScreen` in
  `src/activities/boot_sleep/StatusScreen.cpp` (icon, bitmap title, subtitle
  from `tr()`). Image sleep screens (cover, custom) show no screen before the
  image: the panel goes white, then the image is drawn, in portrait. The brand line "CrossPoint Kaft fork v" is
  in `BootActivity.cpp`.
- Quick resume (the Sleep screen choice, or on timeout) keeps the screen and
  adds a moon in the corner. If the screen is in grays,
  `renderLastScreenSleepScreen` adds the moon in a gray frame over the recorded
  levels, so only the moon's square changes.
- Version: Kaft has its own number, `[kaft] version` in `platformio.ini`
  (`[crosspoint] version` stays the upstream version). `scripts/git_branch.py`
  turns it into the string the device shows: `0.1.0` for a release build
  (`KAFT_RELEASE=1`, set by `.github/workflows/kaft-release.yml`), otherwise
  `0.1.0-dev.<commit count>-<commit>` with a `+` for uncommitted changes. The
  updater reads this repository's releases and looks for
  `kaft-<tag>-metalio_eink4_plus.bin` (`src/network/OtaUpdater.cpp`), so
  release tags are the bare version. The README has the release steps.
- Artwork comes from Figma exports kept in `assets/kaft/` (node ids in the
  header of the script). One command rebuilds `src/images/ScreenArt.h`,
  `src/components/icons/tabIcons.h`, `statusBarIcons.h`,
  `controlCenterIcons.h` and `kaftIcons.h` (list, header and picker icons):
  `python3 scripts/make_screen_art.py` (needs `rsvg-convert` and ImageMagick
  `magick`). All masks are drawn through `drawMaskIcon`
  (`src/components/MaskIcon.h`).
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
  (Settings, Transfer) draw a back arrow home (`BaseTheme::tabRootsHaveBack`). The file browser shows its path there as a
  breadcrumb ("SD card > … > folder", `hasBreadcrumbHeader` /
  `drawBreadcrumbHeader`); tapping an ancestor opens it, and the old path band
  at the bottom is gone.
- Library home (Figma "Library — reading now"): on Kaft the Library is the
  home screen (`ActivityManager::goHome`; `HomeActivity` is removed). `BaseTheme`
  hooks `hasLibraryHeader` / `drawLibraryHeader` (logo, "Kaft", frontlight,
  add books, settings), `drawSegmentedFooter` (Reading / Unread / Finished,
  40 px, in a 72 px band where the tab bar was) and `drawReadingShelf`
  (`kaft/KaftLibrary.cpp`: a carousel of the Reading books, most recent
  first and in front, no wrap; up to two neighbours peek out on each side,
  faded toward paper 25% / 50% as in Figma. Covers and the progress bar have
  rounded corners; cover art gets a tone curve (level^1.5) because it reads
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
  unread, Book details, Remove from device). The shelf makes its own cover
  thumbs at the front cover's size, after the Library is on screen
  (`makeNextShelfCover`, one book per quiet loop pass, as list covers). The
  shelf shows its placeholder and "Making covers" in the status line until
  the covers it shows are done, then redraws once; covers further along the
  stack are made without a redraw. Search, manual rebuild and the online icon are not on the Kaft
  Library; OPDS stays a row on Add books.
  While the Library is open, the whole book index sits in PSRAM
  (`LibraryIndexFile::loadIntoPsram`, about 300 bytes a book, up to 2 MB), so
  Unread, Finished and search do not read the card field by field. It is
  freed whenever the index closes: leaving the Library, and before every
  rebuild, so changed books are never read from an old copy.
  For quick page turns and a quick return from a book, the stack keeps the
  gray copies of up to seven cover thumbs in PSRAM (about 220 KB each, also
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
- Scrolling full-screen lists (owner's call: only sheets that cover part of
  the screen turn pages). A swipe scrolls as far as the finger moved, in whole
  rows, at least one and at most a screenful (`UiListActivity::swipeRows`,
  `rowsForSwipeTravel`; the Wi-Fi list calls the latter itself); the grid
  moves by rows of covers. One fast refresh per swipe. The side buttons move
  the highlight and the list follows. The row that does not fit is cut off at
  the bottom (`UiListActivity::themedPartialRow`), and the thin scroll bar at
  the right shows where you are.
- Book covers in lists (Figma 107:11622, "List Item" with a Cover): Unread
  and Finished rows show a 32 x 48 cover in place of the book icon, radius 4,
  a 1 px edge that darkens 10%, the shelf's tone curve; text starts at 60 px
  and the row is 76 + divider (title and one author line; the same height
  without an author). Placeholders
  (surface/placeholder, `KaftShade::PLACEHOLDER`, icon in
  `KaftShade::SECONDARY`): a clock while the thumb is still being made, a picture when the
  book has no usable cover. `BaseTheme::ListRowSpec::cover` / `coverPath`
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
  No swipe-to-delete in the grid. Button focus shows the list's plate around
  the cell (not in the design).
- Library header (other themes' segmented header):
  `BaseTheme::hasSegmentedHeader` / `drawSegmentedHeader`
  (Kaft in `KaftHeader.cpp`). The theme draws the title (or the quoted search
  query, with a back arrow that clears it), refresh (touch boards), search and
  online-catalogs icons in 40 px boxes (online only with OPDS servers
  configured, like the Transfer tab's OPDS row; it calls
  `ActivityManager::goToBrowser`, as Home's OPDS entry does), and the
  Recent / Title / Author segments (32 px, 2 px apart, outer corners 8; the
  selected one is ink). No sort arrow: the design leaves it out, so the
  direction shows only in the list order.
  Segments are equal width, so long translations truncate. The activity
  hit-tests the rects it gets back. With no index (degraded) it falls back to
  a plain title. Other themes keep the FreeInkUI header and tab bar.
- List rows (Figma "List Item"): `kaft/KaftList.cpp` via `BaseTheme::hasRowList`
  and friends. `UiListActivity::drawRows` draws themed rows instead of the
  SDK list (which cannot draw gray two-tone icons, full-width dividers or the
  trash cell) and keeps the viewport, hit rects and swipe-to-delete. Used by
  the file browser, the File transfer tab and the Library. Rows are one line
  (names truncate); File transfer rows add a two-line description, Library
  rows a one-line author (`UiListActivity::rowSubtitleLines`). A
  `ListItem::sectionHeading` becomes a 32 px heading band above its row
  (`rowListHeadingHeight`; Library letters/authors), and the Library also
  shows a clipped last row (`themedPartialRow`). The Library draws no
  "x/y books" readout under a themed list; on touch boards the hold-help
  line (button boards only) goes too, so the list reaches the tab bar.
  The Wi-Fi network list (`WifiSelectionActivity`) also draws themed rows,
  through the shared `components/ThemedRowList`: a "MAC address" row on top,
  a leading signal icon (full / two arcs / one arc at -60 and -70 dBm), a
  trailing lock on encrypted networks and a trailing triangle on "Add hidden
  network...". A gray "Connected" (the radio is joined to it at scan time; the
  scan keeps a live connection) or "Saved" label sits left of the lock. No
  legend line.
- Bottom tab bar (touch only): `src/components/NavTabBar.cpp`. The theme says
  whether there is a bar (`BaseTheme::navBarHeight`; Kaft returns 0, so Kaft
  has no tab bar; Settings > Browse files opens the file browser);
  screens report their tab with `Activity::navTab()`; list screens leave room
  with `UiListActivity::listBottomInset()`. Taps are hit-tested in
  `ActivityManager::loop` only while the last frame drew the bar. Home has no
  menu rows with the bar: Home is touch-only for reaching other tabs on this
  device. Plugins is a row in Settings and OPDS a row on Transfer; the one
  rule is `NavTabBar::extraEntries`, read by Home, Settings and Transfer.
- Control panel (Figma "Frontlight panel"): a theme hook
  (`BaseTheme::hasControlCenter`, `layoutControlCenter`, `drawControlCenter`),
  so only Kaft draws it (`kaft/KaftControlCenter.cpp`); other themes keep the
  FreeInkUI sheet. `FrontlightPanelActivity` registers the hit rects and runs
  the actions. The zzz tile sets `deviceSleepRequested` (main.cpp loop sleeps).
  A -/+ tap is one fast refresh. So that the old digits do not blink back
  during it, the SDK turns black pixels straight into the light gray behind
  them (`pullBlackToGray` in `EpdiyDriver.cpp`, see `docs/gray16-tuning.md`).
  The warmth button toggles 0% and the last warm value. Everything below the
  panel gets a light black veil on the first frame (`GfxRenderer::veilGray`, gray
  frames only, not repeatable: later frames keep it). Experiment: 20% in code
  for the design's 10%, because the panel draws level 3 with half the flash of
  level 2 and the two look about the same (`kGrayUiLevels`). Icons:
  `controlCenterIcons.h`, made by `scripts/make_screen_art.py`.
  The panel has 3 square tiles (sleep device, invert colors, Bluetooth; the
  Bluetooth tile only when compiled in): refresh, orientation and the touch
  reader controls tile of the generic sheet are left out on Kaft.
  The veil needs a gray frame. Sleep now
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
  design px tall (310x40, label centred). There is no Cancel row: tap outside
  the sheet, press Back, or swipe down to dismiss. A swipe down scrolls back
  a page when the list is scrolled down, and closes the sheet when it is at
  the top (`OptionPopup::handleInput`). The 30% veil above the
  sheet is applied once per show and again only when the host cleared the page
  (`GfxRenderer::clearCount`). Fonts: Allo 18 bold title, 12 gray subtitle, 15
  body, 15 bold pills (Medium is drawn Bold). Delete and Forget options get a
  trash icon before the label, matched by their translated label. The Wi-Fi save and forget prompts use this
  sheet too (title, network name as subtitle, question); closing it without a
  choice counts as No / Cancel.
- The Metalio build has no Noto Sans. Its built-in reading font is Allo,
  loaded from the same flash bytes as the UI font (`loadBundledReaderTtf` in
  `src/SdCardFontSystem.cpp`) and shown as "Allo" in the font list. A font
  from the card still takes its place. Flash is about 79% full.
- Dictionary definitions and book descriptions draw in the UI body font
  (`DICT_TEXT_FONT_ID` in `src/util/DictHtmlPages.h`), not the reading font.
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
  line height, word and letter spacing, paragraph indentation, text alignment,
  screen margin, publisher fonts, image display) and the Font sheet itself
  (Font, Font size, Font weight, Text anti-aliasing, Focus reading) are sheets
  over the live book
  (`Sheet::overPage`, `EpubReaderActivity::isTextSheet`); the Status bar
  screens are a full-screen panel with the real status bar as their preview.
  The live sheets have
  no header band and no dim: the book stays fully visible above the sheet, so
  each change is seen on the real page. Every sub-sheet, live or dimmed, is at
  most 60% of the screen height in portrait, 80% in landscape
  (`ReaderToolbarUi::kMaxSheetPercent*`, `rowBudget`/`rowHeight`); a dimmed
  sheet also stays below the header band (`bandRowBudget`). Rows that don't
  fit, counted by their real height, go to the next page with the bottom pager,
  never a scroll, and spread evenly over the fewest pages (`pagedRows` in
  `EpubReaderActivity::buildMenuSheet` finds the lowest page height that still
  needs no more pages). The main menu and More actions don't page. Pickers open
  on their choice's page.
  A row inside a sheet that opens another sheet and has no value of its own shows
  how many rows that sheet has now ("5 options", `STR_N_OPTIONS`/`STR_ONE_OPTION`):
  today Page turning in Advanced settings. Main menu tiles don't get it (owner).
  The count comes from the row list the sheet builds (`pageTurningRows`), so
  hidden rows aren't counted.
  Font > Font (the family picker) is one of them: a radio list of the built-in font (Kaft
  mark) and the SD families, "Variable" when the font file has an `fvar` table
  (`SdCardFontFamilyInfo::variable`, read at scan). A tap re-lays out the book.
  Auto page turn (in Advanced settings > Page turning) is a segmented control.
  Advanced settings has Image display and Dictionary (a radio list of the
  scanned folders, read once when the sheet opens) and Status bar (first row, value "Customize"), then Page
  turning (Tap targets, Next/Previous page gestures, Page turn long press, which
  acts on held buttons and held taps alike, and Auto page turn), with its option
  sheets. The buttons act everywhere, so their mapping lives in Settings >
  Controls > Button mapping (see below). Haptic feedback lives
  in Settings > Controls > Haptic feedback (it applies everywhere), not in the
  reader menu. More actions holds only the three
  action tiles. The main menu, Navigation, Go to %, More actions, the
  list sheets Spacing & layout and Advanced settings, Dictionary, Page
  turning and its sheets (incl. Auto page turn) use the main menu's look (header
  band, dimmed book), with the same height cap as the live sheets.
  A child row (`Item::child`: Publisher fonts under Embedded style, Chapter
  markers under the Book progress bar) has a 24 px arrow icon and its label and
  description at x = 52. A segmented control block is 16 px all round (Figma
  261:55399, `SEGMENT_PAD`; 16 px gap above its caption). A sheet header's value
  (e.g. "+20%", "14pt") is Figma heading: Allo 16/21 SemiBold in #5c5b59
  (`UI_HEADING_FONT_ID`, wght 600, drawn in `kaftReaderSubHeader`). Status bar is a full-screen panel
  (`Sheet::fullScreen`, `bottomReserve`): status row, back header and rows on an
  opaque page, stopping above the reader's real status bar, which stays visible
  as a live preview. Each change re-lays out the book and the panel's bottom
  edge follows the new bar height; its option screens (page numbers, progress
  bar with chapter markers and thickness, title, clock) are radio lists.
  Each text setting opens its own sheet over the book instead of a scrolling
  pop-up: segmented controls (Font weight, Reading orientation with icons,
  Line height, Word spacing, Letter spacing, Paragraph indentation), sliders
  with static min/max labels and the value in the header (Font size, Screen
  margin, Go to %), radio lists (Text alignment, Publisher fonts). A choice
  applies live and the sheet stays open. Publisher fonts is hidden while
  Embedded style is off (its saved value is kept). Rows can carry a
  description line (`Item::detail`, up to 3 lines). The menu's small text
  uses a 14 px Allo face (`UI_SMALL_FONT_ID`: one more FreeType face over the
  shared Allo data, glyph cache budget 32 KB per style, in PSRAM). Row values
  on the sheets are Allo Medium 15 px in the secondary gray
  (`UI_VALUE_FONT_ID`), the same as Settings rows; labels stay SemiBold.
  Tile labels are 14 px at the weight of a list row's label (wght 700,
  `UI_TILE_FONT_ID`, one more FreeType face), the owner's choice; they were
  Medium (500).
  With a sheet open, a live re-layout pushes page and sheet in one refresh
  (with text smoothing off, or pictures in night mode, the page shows first).
  Go to % is a sheet with a slider; Chapters is a full screen whose X closes
  the menu and returns to the book. Its entry holding the current page (the
  same `currentTocIndex` as the Navigation row) shows "You are here" in the
  row's value slot (Figma 244:15893, `EpubReaderChapterSelectionActivity::
  refreshTocWindow`), in Allo Medium like Figma (`UI_VALUE_FONT_ID`, 15 px
  wght 500, one more FreeType face like `UI_SMALL_FONT_ID`, through
  `ThemedRowOptions::valueMedium`), and the list opens on that
  entry. Sliders (Go to %, Font size, Screen margin) are 16 px from the sides and
  12 px above and below, then a divider, flush to the sheet foot (Figma
  255:41841, 261:54866). The Font sheet's first row and the family picker are
  titled "Font family" (`STR_READER_FONT_FAMILY`); the tile and sheet stay
  "Font". The control panel opened from the menu header (sun) returns to the
  sheet it was opened from (`openReaderMenu(from)`). Save clipping and Dictionary lookup left
  the menu and return after text selection. The menu draws its own header band,
  not the shared Kaft header, so shared header changes do not reach it (known
  debt). Leaf actions still dispatch through `EpubReaderMenuActivity::MenuAction`
  and `onReaderMenuConfirm`; keep that code.
- Keyboard (Figma "Keyboard"): a theme hook (`BaseTheme::hasKeyboard`,
  `keyboardPanelHeight`, `drawKeyboard`; Kaft in `kaft/KaftKeyboard.cpp`).
  `KeyboardEntryActivity` keeps the layouts, selection and input. Key labels
  use Allo Medium at 20 px (`UI_KEY_FONT_ID`). Panels on the bottom edge are
  placed with `UITheme::getBottomDock()`. A tapped key is drawn pressed through
  `KeyboardDrawSpec::flashValue` in the same frame as its letter, and cleared after
  `FLASH_IDLE_MS` without taps. `I2cBusLock` raises the holder's priority during
  I2C transfers so taps still register during an e-ink refresh.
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
  System (`SettingsSection::General`). Settings now has System, Display,
  Controls, Library and Connectivity. Browse files is the first row of Settings
  (see "Settings screens" below) and the only way into the file browser on touch. It opens the file browser as a child of
  Settings (`closeToCaller`), so Back at the root returns to Settings. The
  breadcrumb header draws the Figma back box at x=8 and the path from x=52
  (`drawBackBox` in `kaft/KaftHeader.cpp`); a tap on the box is a Back press.
  The Status bar settings screen (`StatusBarSettingsActivity`) is removed; those
  settings stay in the shared list and on the web page, and move into the reader
  menu's Advanced settings. Hidden on the device but still saved and on the web page
  (`SettingInfo::withDeviceHidden`): text settings, orientation, tap targets,
  invert colors, image display, dictionary choice, save vocabulary lookups,
  vibration and intensity, and the page-turn controls (long-press page turn,
  tilt, side button layout and shortcuts, next/previous page gestures, touch
  reader controls, footnote back on the power button), which are moving into
  the reader menu; on other boards front-button follow orientation, back to
  file browser and the Picco slide switch. Kept: web font upload and delete
  (`FontInstaller`). Not handled: other boards. Without PSRAM `goHome` still
  opens the Library (no menu Home), and the reader menu is always the sheet
  (it needs a screen-sized buffer); a saved "Show reader menu: Off" now behaves
  as Tap. Kaft is only supported on the Metalio.

### Button mapping (Settings > Controls)

Figma "Button mapping" (node 308:68959; per-device screens 338:59519 Metalio 4 Plus and 338:59534
Xteink X4 Pro, device art in the "Devices" component 293:9696 / 293:9695). Code:
`ButtonMappingActivity` (`src/activities/settings/`). A device drawing with a
numbered badge by each button, then one row per button: 1 Shortcut,
2 Volume (the shared Side buttons layout), 3 Power, 4 Home. Shortcut, Power and Home list every action
that is set (tap, double tap, hold; short click, double click for Power; "Ignore" is skipped), comma
separated, first word capitalised and the rest lower case, cut with "…" when too long. The
design's Home row shows "3"; it is built as 4 to match the badge on the drawing. On the X4 Pro the rows
follow its drawing: 1 Power, 2 Left, 3 Right, 4 Home. Left and Right are the one side-key setting shown
per key (left is up, right is down): each shows its page turn and menu direction ("Previous, up",
"Next, down"; "Up" / "Down" when the reader ignores the keys) and both open the same "Side buttons"
screen. Power stays a setting, as on the 4 Plus.
Other themes get the rows without art. Rows open `ButtonOptionsActivity` (one class, `Kind` Shortcut / Home / Volume / Power): Kaft list rows
(bold title, current value at the right, optional description) in the reader menu's style; a row with
choices opens `ButtonChoiceActivity`, a full screen of radio rows (checked on the current value, a tap
applies and returns; the list scrolls and opens with the current value in view), an on/off row flips on tap and shows On / Off. Shortcut and Home:
Tap, Double tap, Long press. Volume ("Volume buttons"): Side buttons (value in short form, sheet in full),
Orient side buttons (with a description), Page turn long press. Power: Short click, Double click
(where the board has it), Quick return from links (only while a power action is Links and footnotes) and a locked
"Hold: Power off" note. The Power button row is gone from the Controls root, so Controls holds Button mapping
and Vibration. The Home gestures row is gone from the
Controls root: the Home row here is the way in. The side keys are one shared setting, and the front
Previous/Next keys follow them, so there is one Volume row. Menus always use up/down on the side keys;
the layout only changes page turning in the reader, so "Disabled" shows as "Up/down" in the mapping row.
The drawing scales to the free space and the badges keep their size, at the same gap and the same
fraction of the drawing's height, so they follow the buttons; a 1 design px divider sits above the rows.
A tap on the header back button vibrates (`MappedInputManager::wasHeaderBackTap`, checked in
`ActivityManager::loop`). Art: `assets/kaft/icons/button-device.svg` (4 Plus) and
`button-device-x4pro.svg`, each with its badge positions in `KaftList.cpp` (`kDeviceArt`),
`badge-*.svg`, `device-badge-*.svg` (Figma exports, node ids in the design),
generated into `buttonDeviceArt.h` and `kaftIcons.h` by `make_screen_art.py`.
Theme hook `BaseTheme::drawButtonDevice` (Kaft: `KaftList.cpp`) draws the art at
the design offsets; `ListRowSpec::muted` and `UiListActivity::rowTrailingIcon/rowMuted`
carry the locked "Hold" note row of the Power screen. The art sits above the rows, which end flush at the
bottom (above the bezel inset only) with no line under the last row (`ListRowSpec::divider`).

### Settings screens (Figma section 328:73153)

Root (`SettingsListActivity`, Figma "Settings"): Browse files, Plugins (the number of installed
plugins, one `PluginLocations::scanPlugins()` per visit; only while the plugin system is on), System,
Display, Controls, Library, Connectivity, each with a 24 px icon in the secondary gray
(`assets/kaft/icons/settings-*.svg`, `plugins.svg`, `advanced.svg`), then the version centred at the
bottom ("Version " + `CROSSPOINT_VERSION`). Rows start right under the header.

Sections (`SettingsActivity`): Kaft list rows (`drawThemedRowList`), values in label/medium
(`UiListActivity::rowValueMedium`), on/off settings as the Figma toggle (`ListRowSpec::toggle`,
drawn with the reader menu's `kaftReaderToggle`; a description keeps the toggle's column free). A
setting with choices opens `ButtonChoiceActivity` (radio rows), which now also takes runtime
labels. Rows that don't fit are reached by scrolling.
Kaft shows only the designed rows: a shared setting with no row here is logged, not shown (other
themes still list it at the end). Order:
- System: Language, Keyboard layouts, Show hidden files, Show file extensions, Clock ("5 options"),
  SD card firmware update, About, Clear reading cache; Check for updates is the button under the list
  (`BaseTheme::drawWideButton`; a list row on boards without touch).
- Display: Auto warmth, UI font, Show battery % (Always / Hidden in reader / Never: the stored
  `hideBatteryPercentage` values in the same order), Sleep screen, Time to sleep, Restore light on
  wake, Quick resume on timeout (with a description), Refresh frequency. UI font opens a screen with
  Font, Size and Text weight; Sleep screen opens Show, Cover fit and Cover filter (the two cover rows
  only for a cover sleep screen). These sub-screens are `SettingsGroup` pages of `SettingsActivity`.
- Controls: Button mapping ("N options", one per button), Haptic feedback ("On touch, low"), which
  opens Vibrate and Intensity.
- Library: Use book metadata, Refresh library ("Tap to refresh"). Not on the device any more (still
  saved and on the web page): Hide new files in recent and Clear read books from recent list (the
  Kaft shelves ignore them) and Move finished books to read folder (it still moves finished books to
  `/read` when on; hidden until the owner decides).
- Connectivity: Wi-Fi networks, Bluetooth page turner (Off / On / the remote's name while
  connected), CrossPoint sync (the user name), OPDS servers ("N servers"), Plugins (Enabled /
  Disabled, a radio screen).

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
The screen's header shows the live warmth ("40%") at the right of the title, in the reader
sub-header's value style (`BaseTheme::drawValueHeader`, `KaftHeader.cpp`). It redraws when the
warmth changes while open; `onSettingsChanged` applies the schedule at once so a changed setting
needs one redraw.

Sub-screens without a Figma frame (designed in the same language, for the owner to review):
- Single choices are `ButtonChoiceActivity` radio screens: Language (every language in its own
  name), Time to sleep (1, 2, 5, 10, 15, 20, 30 min, Never, plus a saved time that is none of
  these), Clock > Time zone (the UTC offset as the row value, `setValues`), Daylight saving, Clock
  format. `LanguageSelectActivity` and `TimezonePickerActivity` are gone; `IntervalSelectionActivity`
  has no Settings caller any more.
- Lists use the designed rows, flush under the header (`setThemedListMargins`), with values in
  label/medium and on/off rows as toggles: Clock, Keyboard layouts, Button options. Long lists
  scroll, with the row that does not fit cut off at the bottom. A radio screen opens with the
  cursor on the current choice.
- OPDS server fields: the "For Calibre, add /opds to your URL" hint is the URL row's description.
  A Kaft row with a description draws its value (or toggle) on the title line and the description
  under both.
- Flow screens share one layout (`src/components/StatusMessage.*`): the header, then a title
  (heading, 16 px SemiBold) and a body (15 px) centred in the free space, a progress bar under them
  while working, and a wide button at the bottom where the screen asks to confirm (Check for
  updates: Update; Clear reading cache: Clear; SD card firmware update: Update). The button replaces
  the old confirm popups; Back cancels (`statusConfirmInput`). Result screens still close on a tap anywhere or Back. Used by
  `OtaUpdateActivity`, `ClearCacheActivity`, `SdFirmwareUpdateActivity`, `ClockSyncActivity` and
  `KOReaderAuthActivity`.

File browser rows (Figma "SD card", "Examples"): icons per kind in the secondary gray (folder, book
for epub/xtc/txt/md, image, font for .ttf/.otf, any other file; `assets/kaft/icons/file-*.svg`) and
the extension in label/medium. Other themes keep `UITheme::getFileIcon`.

### Status line (waiting states, step 1)

The black "Loading" pill from CrossPoint is gone on Kaft. A short message
shows in one quiet spot instead (proposal: `docs/proposals/waiting-states.md`,
patterns B and E).

- One component: `src/components/StatusLine.{h,cpp}` (`statusline::`). `set()`
  keeps a message for the next redraw (no refresh of its own); `show()` paints
  it now for work that blocks the main loop (clears the strip, draws, one fast
  refresh: on the E-Ink 4 Plus only the changed pixels move). Two tones:
  Working (secondary gray #5c5b59) and Note (primary). A note set with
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
- Chapter builds: "Preparing this chapter" at once when the build is known to
  be long, else after 1 s. The build lends the framebuffer and gets it back
  white, so the page is copied to PSRAM first (`takeBuildPageSnapshot`, 104 KB,
  freed after the build) and put back before the line is painted. The forced
  full refresh after the build message is gone.
- Bluetooth: "Connecting Bluetooth" and the other link notes use the same
  reader slot (`readerNote`), whether or not the status bar shows a title.
  The string lost its "…": the status line uses no ellipsis.
- Wi-Fi: with a saved network, `WifiSelectionActivity` draws no screen while it
  finds and joins it; "Finding Wi-Fi" / "Connecting to Wi-Fi" goes over the
  screen below (`quietPhase`, `updateStatusLine`). The list, password, save
  prompt and errors are full screens as before. KOReader sync shows "Syncing"
  then "Synced" over the book page; the progress choice, upload prompt and
  failures stay full screens.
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
  `set()` notes (Settings library refresh, OPDS save errors) show nothing.
- Copy: "One moment" (restarts, setting a sleep cover) is the one generic
  message; nothing more specific is true there.
- Unused strings left in `english.yaml` (`STR_LOADING_POPUP`,
  `STR_BOOKMARK_ADDED`, ...) stay for CrossPoint merges; the generator reports
  them as unused.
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
  Figma's "4 shades" (0, 5, 10, 15). List row icons are icon/secondary, and
  icon/primary on a highlighted row; the missing-cover icons are
  icon/secondary (`drawRowIcon`, `kaftBookCover`). `CROSSPOINT_GRAY_UI_4TONE` (in
  `lib/hal/HalDisplay.h`, X4 Pro) picks the set at build time. Figma's "Gray"
  collection has both sets as modes, "16 grays (Metalio)" and "4 grays (X4
  Pro)"; the UI tokens alias it. The "4 grays" mode shows the tokens' X4 Pro
  values. The panel itself rounds any other level (text edges, covers, veils)
  as 0-2 white, 3-7 light, 8-12 dark, 13-15 black (`displayGray4Frame`), so
  levels 1 and 2 show as white on the X4 Pro. Night frames in Figma set
  "4 shades" to its warm Dark mode.
- Grays: the X4 Pro has four tones. Gray UI frames are on for it; each level
  (text edges included) goes to the nearest tone, flat (`displayGray4Frame` in
  `lib/GfxRenderer/GfxRenderer.cpp`). A new screen or a change in more than
  25% of panel rows (`kDirectChangedRowsPercent`, per-row checksums in
  `smallGray4Change`) uses the panel's Direct gray waveform: clean, one full
  flash. A smaller change uses the overlay path (differential B/W base, then
  a gray pass) with no flash; after a Direct frame the SDK driver continues
  from its B/W base (`resumeAfterDirectGray`). Scroll steps are marked
  (`markScrollFrame`) and take the overlay path once a frame is recorded; one
  Direct frame follows about 1.2 s after the last step (`scrollSettleDue`).
  Covers are dithered between the four
  tones (`recordBitmapGray`); UI never is. Book pages keep CrossPoint's own
  anti-aliased path, except while the reader menu sheet is open: then the page
  is drawn into the sheet's gray frame, so a setting change does not flash.
- Header: the bezel covers the top 9 panel rows, so the X4 Pro's
  `headerOffsetY` is 7 (SDK `BoardConfig.h`).
- Touch: the pressed state waits 400 ms on the X4 Pro (`MappedInputManager.h`).
- Font size sheet: real points, `readerSizeSteps` / `readerSizeLabel` in
  `src/ReaderFontSizes.cpp`. The stored size stays in the 150 DPI unit.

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
