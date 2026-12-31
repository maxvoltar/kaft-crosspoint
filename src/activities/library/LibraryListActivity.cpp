#include "LibraryListActivity.h"

#include <BoardConfig.h>
#include <Epub.h>
#include <FreeInkUIIcon.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryText.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string_view>

#include "BookSeriesStore.h"
#include "BookTitleStore.h"
#include "CrossPointSettings.h"
#include "HapticFeedback.h"
#include "HiddenBooksStore.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "ReadStateStore.h"
#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/library/BookDetailsActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/FocusVisibility.h"
#include "components/HeaderBackTapTarget.h"
#include "components/StatusLine.h"
#include "components/ThemedRowList.h"
#include "components/UIScale.h"
#include "components/UITheme.h"
#include "components/icons/headerIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/search32.h"
#include "fontIds.h"
#include "sync/BookChanges.h"
#include "util/BookCacheUtils.h"
#include "util/BookProgress.h"
#include "util/BookThumbs.h"
#include "util/BooksFolder.h"

namespace fui = freeink::ui;

namespace {
constexpr int SIDE_PADDING = 12;

// Side clearance for the footer text in the panel's bottom corners.
int bottomCornerClearance() {
  const auto& board = BoardConfig::ACTIVE;
  return board.bottomCornerRadius != 0 ? board.bottomCornerRadius : board.cornerRadius;
}

constexpr unsigned long LONG_PRESS_MS = 1000;

constexpr int RECENT_TAB = 0;
constexpr int TITLE_TAB = 1;
constexpr int AUTHOR_TAB = 2;
constexpr int TAB_SLOTS = AUTHOR_TAB + 1;
// Kaft's shelves take the same tab slots: Reading, Unread, Finished.
constexpr int READING_TAB = RECENT_TAB;
constexpr int UNREAD_TAB = TITLE_TAB;
constexpr int FINISHED_TAB = AUTHOR_TAB;
constexpr char KAFT_BRAND[] = "Kaft";
static_assert(TAB_SLOTS <= BaseTheme::SEGMENTED_HEADER_MAX, "every tab needs a segment in the themed header");

constexpr bool isDescending(const library::SortOrder order) {
  return order == library::SortOrder::RecentDesc || order == library::SortOrder::TitleDesc ||
         order == library::SortOrder::AuthorDesc;
}

constexpr bool isRecentSort(const library::SortOrder order) {
  return order == library::SortOrder::RecentAsc || order == library::SortOrder::RecentDesc;
}

constexpr bool isAuthorSort(const library::SortOrder order) {
  return order == library::SortOrder::AuthorAsc || order == library::SortOrder::AuthorDesc;
}

constexpr library::SortOrder orderForTab(const int tab, const uint8_t descendingTabs) {
  const bool descending = (descendingTabs & (1u << tab)) != 0;
  if (tab == TITLE_TAB) return descending ? library::SortOrder::TitleDesc : library::SortOrder::TitleAsc;
  if (tab == AUTHOR_TAB) return descending ? library::SortOrder::AuthorDesc : library::SortOrder::AuthorAsc;
  return descending ? library::SortOrder::RecentDesc : library::SortOrder::RecentAsc;
}

using Cover = BaseTheme::ListRowSpec::Cover;

const char* tabLabelFor(const int tab) {
  if (tab == TITLE_TAB) return tr(STR_LIBRARY_TAB_TITLE);
  if (tab == AUTHOR_TAB) return tr(STR_LIBRARY_TAB_AUTHOR);
  return tr(STR_LIBRARY_TAB_RECENT);
}

// Series are told apart by a hash of their name; 0 is a book without one.
uint32_t seriesHash(const std::string& series) {
  if (series.empty()) return 0;
  const auto hash = static_cast<uint32_t>(library::clixPathHash(series.data(), series.size()));
  return hash != 0 ? hash : 1;
}

// A book's number in its series as it reads: "2", or "1.5".
void formatSeriesNumber(const float number, char* out, const size_t size) {
  if (number == std::floor(number)) {
    snprintf(out, size, "%d", static_cast<int>(number));
  } else {
    snprintf(out, size, "%.1f", static_cast<double>(number));
  }
}

}  // namespace

LibraryListActivity::LibraryListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiTabListActivity("Library", renderer, mappedInput, true) {
  // Three short tab labels: a full-slot pill would stretch across a third of
  // the screen, so cap it at the label plus padding (slots stay put).
  tabPillMaxPad = 16;
}

void LibraryListActivity::onEnter() {
  // One lock across the base lifecycle AND the data phase: the base onEnter
  // schedules a paint, and the render task must not read the index or the
  // filter before they are in place. The rebuild also needs the lock: the
  // render task's SD-loaded fonts read glyph data at draw time, and the walk
  // needs the card to itself.
  RenderLock lock(*this);
  UiTabListActivity::onEnter();
  app.on(ACTION_SEARCH, &LibraryListActivity::searchActionTrampoline, this);
  app.on(ACTION_REBUILD, &LibraryListActivity::rebuildActionTrampoline, this);
  app.on(ACTION_BACK, &LibraryListActivity::backActionTrampoline, this);

  // Recent is backed by the resident store. Prune before opening the index so
  // its persistence write never overlaps the long-lived index reader.
  if (RECENT_BOOKS.pruneMissing()) RECENT_BOOKS.saveToFile();

  // Rebuild when the index is missing, invalid, or was built with the other
  // metadata mode. Otherwise entering the screen stays instant.
  const bool readMetadata = SETTINGS.libraryUseMetadata != 0;
  const bool rebuildNeeded = library::isLibraryIndexDirty() || !index.open(library::libraryIndexPath()) ||
                             index.header().metadataEnabled != readMetadata;
  if (rebuildNeeded) {
    index.close();
    GUI.releaseReadingShelf();  // books changed, so covers kept from the last visit may be old
    statusline::show(renderer, tr(STR_STATUS_FINDING_BOOKS));
    rebuildIndex();
    statusline::clear();
    if (!index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot open library index");
  }
  degraded = index.isOpen() && index.ranksDegraded();
  seriesCollected = false;
  readingBylinePath.clear();
  if (index.isOpen() && index.dedupDegraded()) {
    LOG_ERR("LIB", "index was built without duplicate detection");
  }
  resolvePinned();
  if (kaftShelves()) {
    refreshReading();
    startShelfCovers();
  }

  // Entered while Confirm was still held (typical when launched from the home
  // menu): ignore its release, or we would open whatever sits at row 0.
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  requestUpdate(true);
}

void LibraryListActivity::requestUpdate(const bool immediate) {
  updateRequested = true;
  UiTabListActivity::requestUpdate(immediate);
}

// Missing covers are made only on a quiet pass: no frame waiting, no popup,
// no button or finger down. One per pass, so input between books stays live.
void LibraryListActivity::loop() {
  int x = 0;
  int y = 0;
  if ((coverWork || shelfCoverWork) && !updateRequested && !optionPopup.isActive() && !gpio.wasAnyPressed() &&
      !gpio.wasAnyReleased() && !gpio.wasTouchActivity() && !mappedInput.isScreenTouchHeld(x, y) &&
      !mappedInput.hasRemoteClick() && !gpio.rawInputActive()) {
    if (coverWork) {
      makeNextListCover();
    } else {
      makeNextShelfCover();
    }
    return;
  }
  UiTabListActivity::loop();
}

void LibraryListActivity::onExit() {
  if (shelfRedraw) statusline::clear();  // the covers' message stays behind
  shelfRedraw = false;
  sideSwipe.end();
  index.close();
  Activity::onExit();
}

// close() frees the in-memory index, which the render task may be reading.
void LibraryListActivity::closeIndex() {
  RenderLock lock(*this);
  index.close();
  seriesCollected = false;
  readingBylinePath.clear();
}

bool LibraryListActivity::rebuildIndex() {
  library::BuildStats stats;
  const bool ok = library::buildLibraryIndex(booksFolderOnCard(), stats, SETTINGS.libraryUseMetadata != 0);
  if (!ok) {
    LOG_ERR("LIB", "index build failed");
    return false;
  }
  LOG_INF("LIB", "reconciled: %u unchanged, %u added, %u renamed, %u removed, %u enriched (%u dup, %u unreadable)",
          static_cast<unsigned>(stats.unchanged), static_cast<unsigned>(stats.added),
          static_cast<unsigned>(stats.renamed), static_cast<unsigned>(stats.removed),
          static_cast<unsigned>(stats.enriched), static_cast<unsigned>(stats.duplicatesDropped),
          static_cast<unsigned>(stats.unreadableSkipped));
  if (stats.dedupDegraded) LOG_ERR("LIB", "rebuild completed without duplicate detection");
  return true;
}

void LibraryListActivity::swallowHeldReleases() {
  lockNextConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  lockNextBackRelease = mappedInput.isPressed(MappedInputManager::Button::Back);
}

int LibraryListActivity::selectedEntry() const {
  const int entry = ringPos() - 1;
  return entry < 0 ? 0 : entry;
}

// The pinned overlay applies only to the shelf that reads as "what am I up
// to": the unfiltered Recent sort, newest first. A search result is a flat
// list the reader narrowed down on purpose, and the ascending toggle asks for
// oldest-first, which pinned fresh reads would contradict.
int LibraryListActivity::pinnedCount() const {
  if (kaftShelves()) return 0;
  if (openedOnly()) return pinnedTotal;
  if (activeTabIndex != RECENT_TAB || !query.empty() || !isDescending(sortOrder)) return 0;
  return pinnedTotal;
}

// With the setting on, the unfiltered Recent tab is the store alone, in either
// direction. Search still covers the whole index.
bool LibraryListActivity::openedOnly() const {
  if (kaftShelves()) return false;
  return SETTINGS.libraryRecentOpenedOnly != 0 && activeTabIndex == RECENT_TAB && query.empty();
}

// Store book behind a pinned entry; the ascending toggle reads the store backwards.
const RecentBook* LibraryListActivity::storeBook(const int entry) const {
  const auto& books = RECENT_BOOKS.getBooks();
  const int count = std::min(static_cast<int>(books.size()), static_cast<int>(pinnedTotal));
  if (entry < 0 || entry >= count) return nullptr;
  return &books[static_cast<size_t>(isDescending(sortOrder) ? entry : count - 1 - entry)];
}

void LibraryListActivity::resolvePinned() {
  // Kaft's shelves pin nothing (pinnedCount), and the lookup opens every recent
  // book and scans the index, which delays each return to the Library.
  if (kaftShelves()) {
    pinnedTotal = 0;
    overlapCount = 0;
    return;
  }
  const auto& books = RECENT_BOOKS.getBooks();
  pinnedTotal = static_cast<uint8_t>(std::min<size_t>(books.size(), RecentBooksStore::MAX_RECENT_BOOKS));
  for (int i = 0; i < pinnedTotal; i++) pinnedAscRows[i] = 0xFFFF;
  if (pinnedTotal > 0 && index.isOpen()) {
    library::BookIdentity identities[RecentBooksStore::MAX_RECENT_BOOKS];
    for (int i = 0; i < pinnedTotal; i++) {
      const std::string& path = books[static_cast<size_t>(i)].path;
      identities[i].pathHash = library::clixPathHash(path.data(), path.size());
      // Size is only a lookup prefilter; 0 (stat failed, e.g. the index handle
      // is the card's one open reader) falls back to hash-only matching.
      identities[i].fileSize = 0;
      HalFile file;
      if (Storage.openFileForRead("LIB", path.c_str(), file)) {
        identities[i].fileSize = static_cast<uint32_t>(file.fileSize());
      }
    }
    if (!index.recentRowsFor(identities, pinnedTotal, pinnedAscRows)) {
      // Without the match the overlay would duplicate every pinned book that is
      // also in the index; better to drop the pins than to show doubles.
      LOG_ERR("LIB", "recent-book lookup failed; overlay disabled");
      pinnedTotal = 0;
    }
  }
  refreshOverlap();
}

void LibraryListActivity::refreshOverlap() {
  overlapCount = 0;
  const int total = static_cast<int>(index.bookCount());
  for (int i = 0; i < pinnedTotal; i++) {
    if (pinnedAscRows[i] == 0xFFFF || pinnedAscRows[i] >= total) continue;
    const uint16_t row =
        isDescending(sortOrder) ? static_cast<uint16_t>(total - 1 - pinnedAscRows[i]) : pinnedAscRows[i];
    overlapRows[overlapCount++] = row;
  }
  std::sort(overlapRows, overlapRows + overlapCount);
}

void LibraryListActivity::openSelectedBook() {
  std::string path;
  if (selectedEntry() < pinnedCount()) {
    const RecentBook* book = storeBook(selectedEntry());
    if (!book) return;
    path = book->path;
  } else {
    if (!index.isOpen()) return;
    const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(rowFor(selectedEntry())));
    if (ordinal == 0xFFFF) return;

    library::ClixRecord record{};
    if (!index.readRecord(ordinal, record) || !index.readPath(record, path)) {
      LOG_ERR("LIB", "cannot resolve path for row %d", selectedEntry());
      return;
    }
  }
  openBookByPath(path);
}

// Shared by row activation and the options menu: the reader screen this opens
// has its own surfaces; a lingering tap flash would gray an unrelated element
// there. The index handle is released first — on hardware only one reader can
// hold a file open at a time, and the reader is about to open files of its own.
void LibraryListActivity::openBookByPath(const std::string& path) {
  app.clearTapFlash();
  closeIndex();
  onSelectBook(path);
}

void LibraryListActivity::activateIndex(const int index) {
  if (groupsCollapsed) {
    expandGroup(index);
  } else if (seriesEntry(index)) {
    openSeriesFor(index);
  } else {
    openSelectedBook();
  }
}

// Row long-press prompts delete wherever grouping does not own the gesture:
// an active search is already a flat list the reader narrowed down on purpose
// ("find it, hold it, delete it"). Unfiltered Title/Author lists keep
// collapse-to-groups. The Recent shelf always opens the row options menu.
bool LibraryListActivity::deleteEligible() const { return !groupsCollapsed && (!query.empty() || !groupable()); }

void LibraryListActivity::onRowLongPress(const int index) {
  if (kaftShelves()) {
    // A series has no sheet of its own; its books do, in its list.
    if (!seriesEntry(index)) openBookSheet(index);
  } else if (isRecentSort(sortOrder)) {
    showRecentBookOptions(index);
  } else if (deleteEligible()) {
    promptDeleteBook(index);
  } else if (!groupsCollapsed && groupable()) {
    collapseGroups(index);
  } else {
    activateIndex(index);
  }
}

// Recent-shelf long-press menu (button hold and touch long-press). The first
// rows may come from RecentBooksStore; the rest are index rows sorted by
// modification time. Only store rows can be removed from recents.
void LibraryListActivity::showRecentBookOptions(const int entry) {
  if (entry < 0 || entry >= listCount()) return;

  std::string path;
  std::string title;
  const bool isStoreRow = entry < pinnedCount();
  if (isStoreRow) {
    const RecentBook* book = storeBook(entry);
    if (!book) return;
    path = book->path;
    title = book->title;
  } else {
    if (!index.isOpen()) return;
    const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(rowFor(entry)));
    library::ClixRecord record{};
    std::string author;
    if (ordinal == 0xFFFF || !index.readRecord(ordinal, record) || !index.readPath(record, path) ||
        !rowTextFor(entry, title, author)) {
      LOG_ERR("LIB", "cannot resolve Recent row %d", entry);
      return;
    }
  }

  const char* STORE_OPTIONS[] = {tr(STR_OPEN), tr(STR_REMOVE_FROM_RECENTS), tr(STR_DELETE), tr(STR_LIBRARY_REBUILD)};
  const char* INDEX_OPTIONS[] = {tr(STR_OPEN), tr(STR_DELETE), tr(STR_LIBRARY_REBUILD)};
  app.clearTapFlash();
  optionPopup.show(tr(STR_LIBRARY), title.c_str(), isStoreRow ? STORE_OPTIONS : INDEX_OPTIONS, isStoreRow ? 4 : 3, 0,
                   [this, path, title, isStoreRow](const int choice) {
                     swallowHeldReleases();
                     switch (choice) {
                       case 0:
                         openBookByPath(path);
                         break;
                       case 1:
                         if (isStoreRow) {
                           promptRemoveRecentBook(path, title);
                         } else {
                           promptDeleteBookByPath(path, title);
                         }
                         break;
                       case 2:
                         if (isStoreRow)
                           promptDeleteBookByPath(path, title);
                         else
                           promptRebuildIndex();
                         break;
                       case 3:
                         if (isStoreRow) promptRebuildIndex();
                         break;
                       default:
                         break;
                     }
                   });
  requestUpdate();
}

#if FREEINK_CAP_TOUCH
void LibraryListActivity::swipeDelete(const int entry) {
  activeNav().selected = entry + 1;
  if (isRecentSort(sortOrder) && entry < pinnedCount()) {
    const RecentBook* book = storeBook(entry);
    if (book) promptDeleteBookByPath(book->path, book->title);
  } else {
    promptDeleteBook(entry);
  }
}
#endif

// Manual index refresh, same card discipline as the onEnter rebuild: the walk
// wants the card to itself, and the render task must not read the index (or
// the filter) around it.
void LibraryListActivity::promptRebuildIndex() {
  RenderLock lock(*this);
  statusline::show(renderer, tr(STR_STATUS_FINDING_BOOKS));
  index.close();
  rebuildIndex();
  statusline::clear();
  if (!index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot open library index");
  resetAfterRebuild();
  requestUpdate(true);
}

void LibraryListActivity::resetAfterRebuild() {
  // Sort positions, group starts, and pinned rows all point into the old order.
  seriesCollected = false;
  readingBylinePath.clear();
  applyFilter();
  if (openSeries != 0 && filteredCount == 0) closeSeries();
  if (kaftShelves()) refreshReading();
  resolvePinned();
  auto& nav = activeNav();
  const int count = listCount();
  if (count == 0) {
    nav.selected = 0;
  } else if (nav.selected > count) {
    nav.selected = count;
  }
  nav.followOnBuild = true;
}

void LibraryListActivity::promptRemoveRecentBook(const std::string& path, const std::string& title) {
  const bool reopenIndex = index.isOpen();
  closeIndex();
  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_REMOVE_FROM_RECENTS), title);
  if (!confirmation) {
    LOG_ERR("LIB", "OOM: recent removal confirmation");
    if (reopenIndex && !index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot reopen library index");
    return;
  }

  startActivityForResult(std::move(confirmation), [this, path, reopenIndex](const ActivityResult& result) {
    swallowHeldReleases();
    if (reopenIndex && !index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot reopen library index");
    if (!result.isCancelled && RECENT_BOOKS.removeByPath(path)) {
      resolvePinned();
      closeRouting();
      auto& nav = activeNav();
      const int count = listCount();
      if (count == 0) {
        nav.selected = 0;
      } else if (nav.selected > count) {
        nav.selected = count;
      }
      nav.followOnBuild = true;
    }
  });
}

void LibraryListActivity::promptDeleteBook(const int entry) {
  if (!index.isOpen() || entry < 0 || entry >= bookRowCount()) return;
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(rowFor(entry)));
  if (ordinal == 0xFFFF) return;

  std::string path;
  library::ClixRecord record{};
  if (!index.readRecord(ordinal, record) || !index.readPath(record, path)) {
    LOG_ERR("LIB", "cannot resolve path for row %d", entry);
    return;
  }
  std::string title;
  std::string author;
  rowTextFor(entry, title, author);
  promptDeleteBookByPath(path, title);
}

void LibraryListActivity::promptDeleteBookByPath(const std::string& path, const std::string& title) {
  // The dialog and the delete both want the card; reopen when we resume.
  closeIndex();
  auto handler = [this, path](const ActivityResult& result) {
    swallowHeldReleases();
    {
      // Same lock rationale as onEnter: the walk wants the card to itself, and
      // the render task must not read the index (or the filter) around the
      // rebuild.
      RenderLock lock(*this);
      if (!result.isCancelled) {
        LOG_DBG("LIB", "deleting %s", path.c_str());
        if (!removeBookFile(path)) LOG_ERR("LIB", "cannot delete %s", path.c_str());
        RECENT_BOOKS.removeByPath(path);  // saves on removal
        READ_STATE.markUnread(path);      // a deleted book is no longer finished
        statusline::show(renderer, tr(STR_STATUS_FINDING_BOOKS));
        rebuildIndex();
        statusline::clear();
      }
      if (!index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot reopen library index");
      if (!result.isCancelled) {
        resetAfterRebuild();
      }
    }
    if (!result.isCancelled) {
      closeRouting();
      requestUpdate(true);
    }
  };

  // Kaft deletes at once: the long-press sheet is the only step.
  if (UITheme::getInstance().isKaft()) {
    handler(ActivityResult{});
    return;
  }

  auto confirmation =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE_ITEM_CONFIRM), title);
  if (!confirmation) {
    LOG_ERR("LIB", "OOM: delete confirmation");
    if (!index.open(library::libraryIndexPath())) LOG_ERR("LIB", "cannot reopen library index");
    return;
  }
  startActivityForResult(std::move(confirmation), std::move(handler));
}

void LibraryListActivity::openSearch() {
  app.clearTapFlash();
  // No key filtering here on purpose. Greying out the letters that lead nowhere
  // was built, tested on device and removed: a letter you can see but cannot
  // reach reads as a broken keyboard, and the eye keeps returning to it.
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_LIBRARY_SEARCH), query, 48,
                                                           InputType::Text);
  if (!keyboard) {
    LOG_ERR("LIB", "OOM: search keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    swallowHeldReleases();
    if (result.isCancelled) return;
    query = std::get<KeyboardResult>(result.data).text;
    applyFilter();
    auto& nav = activeNav();
    if (!query.empty() && filteredCount == 0 && !degraded) {
      // Up from the tab bar reopens Search even with no results.
      nav.selected = 0;
    } else {
      // A non-empty result belongs to the list: land on
      // its first surviving row, not on the strip.
      nav.selected = 1;
    }
    nav.top = 0;
    requestUpdate();
  });
}

void LibraryListActivity::stepTab(const int direction) {
  const int next = (activeTab() + (direction > 0 ? 1 : TAB_SLOTS - 1)) % TAB_SLOTS;
  selectTab(next, false);
}

void LibraryListActivity::onTabAction(const int index) {
  app.clearTapFlash();
  selectTab(index, true);
}

void LibraryListActivity::selectTab(const int index, const bool toggleIfActive) {
#if FREEINK_CAP_TOUCH
  closeSwipeDelete();
#endif
  if (index < 0 || index >= TAB_SLOTS) return;
  // Kaft's shelves have no direction: a tap on the active one changes nothing.
  if (toggleIfActive && index == activeTab() && !kaftShelves()) {
    descendingTabs ^= static_cast<uint8_t>(1u << index);
  }
  activeTabIndex = index;
  sortOrder = kaftShelves() ? library::SortOrder::TitleAsc : orderForTab(index, descendingTabs);
  // The filter and the overlap rows hold positions in the old order, so they
  // must be rebuilt.
  applyFilter();
  refreshOverlap();
  if (kaftShelves()) refreshReading();
  // Tab changes happen only while the bar owns focus. A tab's remembered row
  // must not pull focus back into the list after the switch. Kaft has no tab
  // strip focus: a shelf's first book is selected.
  auto& nav = activeNav();
  nav.selected = kaftShelves() && bookRowCount() > 0 ? 1 : 0;
  nav.top = 0;
  requestUpdate();
}

void LibraryListActivity::toggleSortDirection() { selectTab(activeTab(), true); }

int LibraryListActivity::tabCount() const { return TAB_SLOTS; }

int LibraryListActivity::activeTab() const { return activeTabIndex; }

const char* LibraryListActivity::tabLabel(const int index) const { return tabLabelFor(index); }

fui::TabIndicator LibraryListActivity::tabIndicator(const int index) const {
  if (index != activeTab()) return fui::TabIndicator::None;
  return isDescending(sortOrder) ? fui::TabIndicator::Down : fui::TabIndicator::Up;
}

int LibraryListActivity::bookRowCount() const {
  if (readingTab()) return 0;
  if (filterActive()) return static_cast<int>(filteredCount);
  if (openedOnly()) return pinnedTotal;
  // Pinned books already in the index are skipped below the pins, not doubled;
  // pinned books the index missed still show, so the difference stays split.
  const int pinned = pinnedCount();
  return static_cast<int>(index.bookCount()) + (pinned > 0 ? pinned - overlapCount : 0);
}

int LibraryListActivity::listCount() const { return groupsCollapsed ? static_cast<int>(groupCount) : bookRowCount(); }

// Entry position on screen to row position in the sort order. Identity while
// unfiltered and unpinned, so the shelf costs nothing when nothing is typed.
// With pins active, entries below pinnedCount() belong to the store and must
// not reach this; the rest walk past the pinned books' own sort rows.
int LibraryListActivity::rowFor(const int entry) const {
  if (filterActive()) {
    if (entry < 0 || entry >= static_cast<int>(filteredCount) || !filtered) return 0;
    return filtered[entry];
  }
  const int pinned = pinnedCount();
  if (pinned == 0) return entry;
  int row = entry - pinned;
  for (int i = 0; i < overlapCount; i++) {
    if (overlapRows[i] <= row) row++;
  }
  return row;
}

bool LibraryListActivity::groupable() const {
  return !degraded && !kaftShelves() && !isRecentSort(sortOrder) && bookRowCount() > 0;
}

uint32_t LibraryListActivity::titleInitialFor(const int entry) {
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(rowFor(entry)));
  library::ClixRecord record{};
  if (ordinal == 0xFFFF || !index.readRecord(ordinal, record)) return 0;
  return library::foldedGroupInitial(std::string_view(record.fold, record.foldLen));
}

bool LibraryListActivity::buildGroupStarts() {
  const int count = bookRowCount();
  if (count <= 0) return false;
  if (groupCapacity < count) {
    auto starts = makeUniqueNoThrow<uint16_t[]>(static_cast<size_t>(count));
    if (!starts) {
      LOG_ERR("LIB", "cannot allocate %u-byte group map", static_cast<unsigned>(count * sizeof(uint16_t)));
      return false;
    }
    groupStarts = std::move(starts);
    groupCapacity = static_cast<uint16_t>(count);
  }

  groupCount = 0;
  uint32_t previousInitial = 0;
  std::string previousAuthor;
  std::string title;
  std::string author;
  previousAuthor.reserve(128);
  title.reserve(128);
  author.reserve(128);
  for (int entry = 0; entry < count; entry++) {
    bool startsGroup = entry == 0;
    if (isAuthorSort(sortOrder)) {
      rowTextFor(entry, title, author);
      startsGroup = startsGroup || author != previousAuthor;
      previousAuthor = author;
    } else {
      const uint32_t initial = titleInitialFor(entry);
      startsGroup = startsGroup || initial != previousInitial;
      previousInitial = initial;
    }
    if (startsGroup) groupStarts[groupCount++] = static_cast<uint16_t>(entry);
  }
  LOG_DBG("LIB", "group map: %u groups, %u bytes", static_cast<unsigned>(groupCount),
          static_cast<unsigned>(groupCapacity * sizeof(uint16_t)));
  return groupCount > 0;
}

int LibraryListActivity::groupForBook(const int bookEntry) const {
  int group = 0;
  while (group + 1 < groupCount && groupStarts[group + 1] <= bookEntry) group++;
  return group;
}

bool LibraryListActivity::collapseGroups(const int bookEntry) {
  if (!groupable() || !buildGroupStarts()) return false;
  expandedNav = activeNav();
  groupsCollapsed = true;
  auto& nav = activeNav();
  nav.reset(groupForBook(bookEntry) + 1);
  requestUpdate();
  return true;
}

void LibraryListActivity::expandGroup(const int groupEntry) {
  if (!groupsCollapsed || groupEntry < 0 || groupEntry >= groupCount) return;
  const int bookEntry = groupStarts[groupEntry];
  groupsCollapsed = false;
  activeNav() = expandedNav;
  auto& nav = activeNav();
  nav.selected = bookEntry + 1;
  nav.top = bookEntry;
  nav.followOnBuild = true;
  requestUpdate();
}

void LibraryListActivity::restoreExpandedList() {
  if (!groupsCollapsed) return;
  groupsCollapsed = false;
  activeNav() = expandedNav;
  requestUpdate();
}

// One pass over the sort order, keeping what matches. No index, no cache: at the
// 4096-book format cap this is 4096 comparisons of at most 96 bytes. The result
// array is allocated once with the exact upper bound and fails back to an
// explicit message rather than letting vector growth abort the firmware.
void LibraryListActivity::applyFilter() {
  groupsCollapsed = false;
  groupCount = 0;
  filtered.reset();
  filteredCount = 0;
  filteredSeries.reset();
  filteredSeriesCount.reset();
  filterFailed = false;
  // The header shows the active query in place of the screen title, so the
  // reader can see what narrowed the list without reopening the keyboard.
  headerSearchTitle = query.empty() ? std::string() : "“" + query + "”";
  if (!filterActive()) return;

  // Kaft's Unread and Finished shelves keep the books their read state picks;
  // an open series keeps its own books, whatever their state.
  if (kaftShelves() && openSeries != 0) {
    listSeriesBooks();
    return;
  }
  const bool byShelf = kaftShelves() && !readingTab();
  const std::string needle = query.empty() ? std::string() : library::fold(query);
  const int total = static_cast<int>(index.bookCount());
  if (total <= 0) return;

  auto matches = makeUniqueNoThrow<uint16_t[]>(static_cast<size_t>(total));
  if (!matches) {
    LOG_ERR("LIB", "cannot allocate %u-byte search result buffer", static_cast<unsigned>(total * sizeof(uint16_t)));
    filterFailed = true;
    return;
  }

  uint16_t matchCount = 0;
  std::string author;
  // Shelf paths, read once per row. Reserved here so the loop does not regrow it.
  std::string path;
  path.reserve(128);
  for (int row = 0; row < total; row++) {
    const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(row));
    library::ClixRecord record{};
    if (ordinal == 0xFFFF || !index.readRecord(ordinal, record)) continue;
    if (byShelf && !(index.readPath(record, path) && onShelf(path))) continue;
    if (query.empty()) {
      matches[matchCount++] = static_cast<uint16_t>(row);
      continue;
    }
    if (library::matchesQuery(std::string_view(record.fold, record.foldLen), needle)) {
      matches[matchCount++] = static_cast<uint16_t>(row);
      continue;
    }
    if (const std::string* typed = typedTitle(record, path);
        typed && library::matchesQuery(library::fold(*typed), needle)) {
      matches[matchCount++] = static_cast<uint16_t>(row);
      continue;
    }
    // The stored fold covers the title only, so the author has to be read and
    // folded here. That is the search most worth having: the reader who knows
    // the author usually also knows where the book is, while "emily" finding
    // Alice Hunter is the case the shelf exists to answer.
    author.clear();
    if (index.readAuthor(record, author) && library::matchesQuery(library::fold(author), needle)) {
      matches[matchCount++] = static_cast<uint16_t>(row);
    }
  }
  filtered = std::move(matches);
  filteredCount = matchCount;
  if (byShelf && query.empty()) groupShelfSeries();
}

// The title typed for a book, or nullptr; `path` is scratch.
const std::string* LibraryListActivity::typedTitle(const library::ClixRecord& record, std::string& path) {
  return !BOOK_TITLES.empty() && index.readPath(record, path) ? BOOK_TITLES.find(path) : nullptr;
}

// The series a book is in: as set by hand, else as the index has it (the book's
// metadata or its title). False on a read error; an empty name means none.
bool LibraryListActivity::readBookSeries(const library::ClixRecord& record, std::string& series,
                                         std::optional<float>& number) {
  if (!BOOK_SERIES.empty()) {
    std::string path;
    if (!index.readPath(record, path)) return false;
    if (const auto* set = BOOK_SERIES.find(path)) {
      series = set->series;
      number.reset();
      if (!series.empty()) number = set->number;
      return true;
    }
  }
  return index.readSeries(record, series, number);
}

// Hidden books stay out of their series too.
void LibraryListActivity::collectSeries() {
  seriesCollected = true;
  seriesBooks.reset();
  seriesBookCount = 0;
  const uint16_t total = index.bookCount();
  if (total == 0) return;
  auto books = makeUniqueNoThrow<SeriesBook[]>(total);
  if (!books) {
    LOG_ERR("LIB", "cannot allocate %u-byte series list", static_cast<unsigned>(total * sizeof(SeriesBook)));
    return;
  }
  std::string series;
  std::string path;
  std::optional<float> number;
  uint16_t count = 0;
  for (uint16_t row = 0; row < total; row++) {
    library::ClixRecord record{};
    const uint16_t ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, row);
    if (ordinal == 0xFFFF || !index.readRecord(ordinal, record) || !readBookSeries(record, series, number)) continue;
    const uint32_t hash = seriesHash(series);
    if (hash == 0) continue;
    if (!HIDDEN_BOOKS.getBooks().empty() && index.readPath(record, path) && HIDDEN_BOOKS.isHidden(path)) continue;
    books[count++] = {hash, number.value_or(INFINITY), row};
  }
  std::sort(books.get(), books.get() + count, [](const SeriesBook& a, const SeriesBook& b) {
    if (a.hash != b.hash) return a.hash < b.hash;
    if (a.number != b.number) return a.number < b.number;
    return a.row < b.row;
  });
  seriesBooks = std::move(books);
  seriesBookCount = count;
}

const LibraryListActivity::SeriesBook* LibraryListActivity::booksOfSeries(const uint32_t hash, int& count) const {
  count = 0;
  if (hash == 0 || !seriesBooks) return nullptr;
  const SeriesBook* begin = seriesBooks.get();
  const SeriesBook* end = begin + seriesBookCount;
  const SeriesBook* first =
      std::lower_bound(begin, end, hash, [](const SeriesBook& book, const uint32_t h) { return book.hash < h; });
  while (first + count < end && first[count].hash == hash) count++;
  return first;
}

// The open series' books, in order.
void LibraryListActivity::listSeriesBooks() {
  if (!seriesCollected) collectSeries();
  int count = 0;
  const SeriesBook* books = booksOfSeries(openSeries, count);
  char value[32];
  snprintf(value, sizeof(value), tr(STR_SERIES_BOOKS), count);
  openSeriesValue = value;
  if (count == 0) return;
  auto rows = makeUniqueNoThrow<uint16_t[]>(static_cast<size_t>(count));
  if (!rows) {
    LOG_ERR("LIB", "cannot allocate %d series rows", count);
    filterFailed = true;
    return;
  }
  for (int i = 0; i < count; i++) rows[i] = books[i].row;
  filtered = std::move(rows);
  filteredCount = static_cast<uint16_t>(count);
}

// The shelf's books of each series with more than one book on the device
// become one entry, placed by the series name among the other titles. A book
// with a typed title moves to that title's place the same way. The scratch
// arrays are fallible and the shelf stays a list of single books when they do
// not fit.
void LibraryListActivity::groupShelfSeries() {
  if (!seriesCollected) collectSeries();
  const uint16_t n = filteredCount;
  if ((seriesBookCount == 0 && BOOK_TITLES.empty()) || n == 0 || !filtered) return;

  // Which shelf entries stay where they are. `filtered` is in title order, as
  // are the rows of seriesBooks.
  enum class Place : uint8_t { Stays, InSeries, Renamed };
  auto place = makeUniqueNoThrow<Place[]>(n);
  if (!place) {
    LOG_ERR("LIB", "cannot allocate %u-byte series grouping", static_cast<unsigned>(n));
    return;
  }
  std::fill_n(place.get(), n, Place::Stays);
  uint16_t inSeries = 0;
  uint16_t seriesCount = 0;
  const auto onThisShelf = [&](const uint16_t row) -> int {
    const uint16_t* end = filtered.get() + n;
    const uint16_t* it = std::lower_bound(static_cast<const uint16_t*>(filtered.get()), end, row);
    return it != end && *it == row ? static_cast<int>(it - filtered.get()) : -1;
  };
  for (int first = 0, count = 0; first < seriesBookCount; first += count) {
    const SeriesBook* books = booksOfSeries(seriesBooks[first].hash, count);
    if (count < 2) continue;
    bool any = false;
    for (int i = 0; i < count; i++) {
      const int pos = onThisShelf(books[i].row);
      if (pos < 0) continue;
      place[pos] = Place::InSeries;
      inSeries++;
      any = true;
    }
    if (any) seriesCount++;
  }
  std::string path;
  uint16_t renamed = 0;
  if (!BOOK_TITLES.empty()) {
    for (uint16_t i = 0; i < n; i++) {
      library::ClixRecord record{};
      const uint16_t ordinal = index.ordinalForRow(sortOrder, filtered[i]);
      if (place[i] != Place::Stays || ordinal == 0xFFFF || !index.readRecord(ordinal, record)) continue;
      if (!typedTitle(record, path)) continue;
      place[i] = Place::Renamed;
      renamed++;
    }
  }
  if (inSeries == 0 && renamed == 0) return;

  // An entry that takes its place by another name: a series, or a renamed book.
  struct Group {
    std::string fold;  // the name as the title sort compares it
    uint16_t row;      // the book, or the series' first one
    uint32_t hash;     // of the series; 0 for a book
    uint16_t count;    // the series' books on this shelf
  };
  const uint16_t groupTotal = static_cast<uint16_t>(seriesCount + renamed);
  auto groups = makeUniqueNoThrow<Group[]>(groupTotal);
  const uint16_t entries = static_cast<uint16_t>(n - inSeries + seriesCount);  // renamed books stay in n
  auto rows = makeUniqueNoThrow<uint16_t[]>(entries);
  auto hashes = makeUniqueNoThrow<uint32_t[]>(entries);
  auto counts = makeUniqueNoThrow<uint16_t[]>(entries);
  if (!groups || !rows || !hashes || !counts) {
    LOG_ERR("LIB", "cannot allocate series entries for %u books", static_cast<unsigned>(n));
    return;
  }
  std::string series;
  std::optional<float> number;
  uint16_t g = 0;
  for (int first = 0, count = 0; first < seriesBookCount; first += count) {
    const SeriesBook* books = booksOfSeries(seriesBooks[first].hash, count);
    if (count < 2) continue;
    uint16_t here = 0;
    for (int i = 0; i < count; i++) here += onThisShelf(books[i].row) >= 0 ? 1 : 0;
    if (here == 0) continue;
    Group& group = groups[g++];
    group.row = books[0].row;
    group.hash = books[0].hash;
    group.count = here;
    library::ClixRecord record{};
    const uint16_t ordinal = index.ordinalForRow(sortOrder, group.row);
    if (ordinal != 0xFFFF && index.readRecord(ordinal, record) && readBookSeries(record, series, number)) {
      group.fold = library::fold(series);
    }
  }
  for (uint16_t i = 0; i < n && renamed > 0; i++) {
    if (place[i] != Place::Renamed) continue;
    Group& group = groups[g++];
    group.row = filtered[i];
    group.hash = 0;
    group.count = 0;
    library::ClixRecord record{};
    const uint16_t ordinal = index.ordinalForRow(sortOrder, group.row);
    if (ordinal == 0xFFFF || !index.readRecord(ordinal, record)) continue;
    if (const std::string* typed = typedTitle(record, path)) group.fold = library::fold(*typed);
  }
  std::sort(groups.get(), groups.get() + groupTotal,
            [](const Group& a, const Group& b) { return a.fold != b.fold ? a.fold < b.fold : a.row < b.row; });

  // Merge the other books (already in title order) with these by name.
  uint16_t out = 0;
  uint16_t next = 0;
  for (uint16_t i = 0; i <= n; i++) {
    if (i < n && place[i] != Place::Stays) continue;
    std::string_view title;
    library::ClixRecord record{};
    if (i < n) {
      const uint16_t ordinal = index.ordinalForRow(sortOrder, filtered[i]);
      if (ordinal != 0xFFFF && index.readRecord(ordinal, record)) title = std::string_view(record.fold, record.foldLen);
    }
    while (next < groupTotal && (i == n || std::string_view(groups[next].fold) < title)) {
      rows[out] = groups[next].row;  // a series shows its first book's author and cover
      hashes[out] = groups[next].hash;
      counts[out++] = groups[next].count;
      next++;
    }
    if (i == n) break;
    rows[out] = filtered[i];
    hashes[out] = 0;
    counts[out++] = 0;
  }
  filtered = std::move(rows);
  filteredCount = out;
  filteredSeries = std::move(hashes);
  filteredSeriesCount = std::move(counts);
}

bool LibraryListActivity::seriesEntry(const int entry) const {
  return filteredSeries && entry >= 0 && entry < static_cast<int>(filteredCount) && filteredSeries[entry] != 0;
}

void LibraryListActivity::openSeriesFor(const int entry) {
  std::string title;
  std::string author;
  const uint32_t hash = filteredSeries[entry];
  if (!rowTextFor(entry, title, author)) return;
  app.clearTapFlash();
  RenderLock lock(*this);  // the render task reads the list
  shelfNav = activeNav();
  openSeries = hash;
  openSeriesName = title;
  applyFilter();
  auto& nav = activeNav();
  nav.selected = filteredCount > 0 ? 1 : 0;
  nav.top = 0;
  lock.unlock();
  requestUpdate();
}

// The shelves again, after a book's read state, series or visibility changed.
void LibraryListActivity::refreshShelves() {
  {
    RenderLock lock(*this);
    resetAfterRebuild();
  }
  requestUpdate(true);
}

void LibraryListActivity::closeSeries() {
  openSeries = 0;
  openSeriesName.clear();
  openSeriesValue.clear();
  HeaderBackTapTarget::clear();
  applyFilter();
  auto& nav = activeNav();
  nav = shelfNav;
  const int count = listCount();
  if (nav.selected > count) nav.selected = count;
  nav.followOnBuild = true;
  requestUpdate();
}

// In a series' own list, each book's read state.
bool LibraryListActivity::rowValueFor(const int entry, std::string& value) {
  value.clear();
  if (openSeries == 0) return false;
  char text[32];
  std::string path;
  if (!pathForRow(entry, path)) return false;
  if (READ_STATE.isFinished(path)) {
    value = tr(STR_LIBRARY_TAB_FINISHED);
    return true;
  }
  for (const auto& book : RECENT_BOOKS.getBooks()) {
    if (book.path != path) continue;
    const int percent = loadBookProgress(path);
    if (percent >= 0) {
      snprintf(text, sizeof(text), tr(STR_PERCENT), percent);
      value = text;
      return true;
    }
    break;
  }
  value = tr(STR_LIBRARY_TAB_UNREAD);
  return true;
}

// Staged back-out, shared by the Back button and the header's back arrow:
// clear the search, expand collapsed groups, return focus to the tabs, then
// leave for home.
void LibraryListActivity::handleBackAction() {
  auto& nav = activeNav();
  if (!query.empty()) {
    query.clear();
    applyFilter();
    nav.selected = 0;
    nav.top = 0;
    requestUpdate();
  } else if (groupsCollapsed) {
    restoreExpandedList();
  } else if (!tabsFocused() && !degraded) {
    // Keep the current list and viewport while returning focus to the tabs.
    nav.selected = 0;
    requestUpdate();
  } else {
    onGoHome();
  }
}

void LibraryListActivity::searchActionTrampoline(const fui::ActionEvent&, void* user) {
  static_cast<LibraryListActivity*>(user)->openSearch();
}

void LibraryListActivity::backActionTrampoline(const fui::ActionEvent&, void* user) {
  static_cast<LibraryListActivity*>(user)->handleBackAction();
}

void LibraryListActivity::rebuildActionTrampoline(const fui::ActionEvent&, void* user) {
  static_cast<LibraryListActivity*>(user)->promptRebuildIndex();
}

// The title as shown: the one the reader typed, else the book's own.
bool LibraryListActivity::rowTextFor(const int entry, std::string& title, std::string& author, std::string* fileName) {
  if (!ownRowTextFor(entry, title, author, fileName)) return false;
  std::string path;
  if (!BOOK_TITLES.empty() && !seriesEntry(entry) && pathForRow(entry, path)) {
    if (const std::string* typed = BOOK_TITLES.find(path)) title = *typed;
  }
  return true;
}

// The book's number in the open series goes before its title: "2. Title".
void LibraryListActivity::addSeriesNumber(const int entry, std::string& title) const {
  int count = 0;
  const SeriesBook* books = booksOfSeries(openSeries, count);  // the list's rows, in order
  if (entry >= count || !std::isfinite(books[entry].number)) return;
  char number[16];
  formatSeriesNumber(books[entry].number, number, sizeof(number));
  title.insert(0, std::string(number) + ". ");
}

// Title and author for one entry, read straight from the index. Only ever
// called for rows about to be drawn, so at most a screenful of strings exists
// at once.
bool LibraryListActivity::ownRowTextFor(const int entry, std::string& title, std::string& author,
                                        std::string* fileName) {
  title.clear();
  author.clear();
  if (fileName) fileName->clear();
  if (entry < pinnedCount()) {
    const RecentBook* book = storeBook(entry);
    if (!book) return false;
    title = book->title;
    author = book->author;
    if (fileName) *fileName = book->path;
    return true;
  }
  const uint16_t ordinal = index.ordinalForRow(sortOrder, static_cast<uint16_t>(rowFor(entry)));
  library::ClixRecord record{};
  if (ordinal != 0xFFFF && index.readRecord(ordinal, record)) {
    // The build already decided both fields — from the book's own metadata when
    // it has any, and with one spelling chosen per author across the library.
    // Re-parsing the name here would throw that away, and only works while the
    // name still looks like "Title - Author".
    if (!index.readAuthor(record, author)) author.clear();
    // A series on a shelf goes by the series' name.
    std::optional<float> number;
    if (seriesEntry(entry) && readBookSeries(record, title, number) && !title.empty()) {
      if (fileName) index.readName(record, *fileName);
      return true;
    }
    // The stored title when the book gave one, the filename otherwise.
    if (!index.readTitle(record, title) || title.empty()) index.readName(record, title);
    if (fileName) index.readName(record, *fileName);
  }
  if (title.empty()) title = tr(STR_LIBRARY_UNKNOWN_TITLE);
  return true;
}

bool LibraryListActivity::handleCustomInput() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return true;
  if (kaftShelves()) {
    if (handleKaftInput()) return true;
  } else if (handleHeaderTap()) {
    return true;
  }

  if (lockNextConfirmRelease && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    lockNextConfirmRelease = false;
    return true;
  }
  if (lockNextBackRelease && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    lockNextBackRelease = false;
    return true;
  }

  return false;
}

bool LibraryListActivity::handleButtons() {
  if (kaftShelves()) return handleKaftButtons();
  const int count = listCount();

  // Every hold action fires at the threshold, mid-hold, including the ones
  // that open a dialog (remove-recent, delete). The release that follows is
  // armed as suppressed by wasLongPressed() and consumed globally by
  // ActivityManager::loop() before any activity runs, so it cannot land in
  // the freshly opened confirmation and select its default.
  if (mappedInput.wasLongPressed(MappedInputManager::Button::Confirm, LONG_PRESS_MS)) {
    if (tabsFocused()) {
      if (!degraded) toggleSortDirection();
    } else if (isRecentSort(sortOrder)) {
      showRecentBookOptions(selectedEntry());
    } else if (deleteEligible()) {
      if (count > 0) promptDeleteBook(selectedEntry());
    } else if (!groupsCollapsed && groupable()) {
      collapseGroups(selectedEntry());
    } else {
      activateIndex(selectedEntry());
    }
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    handleBackAction();
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (tabsFocused()) {
      stepTab(1);
      return true;
    }
    if (count > 0) activateIndex(selectedEntry());
    return true;
  }

  return false;
}

void LibraryListActivity::navigateButtons() {
  if (kaftShelves()) {
    navigateKaftRows();
    return;
  }
  const int count = listCount();
  if (mappedInput.wasPressed(MappedInputManager::Button::NavNext) ||
      mappedInput.wasPressed(MappedInputManager::Button::NavPrevious)) {
    navigationStartedOnTabs = tabsFocused();
  }
  buttonNavigator.onNextPress([this, count] {
    if (count > 0) moveRingTo(ringPos() == count ? 1 : ringPos() + 1);
  });
  buttonNavigator.onPreviousPress([this, count] {
    if ((!navigationStartedOnTabs || degraded) && count > 0) {
      moveRingTo(ringPos() <= 1 ? count : ringPos() - 1);
    }
  });
  // Search is an activation: defer it so holding Previous can still step tabs.
  buttonNavigator.onPreviousRelease([this] {
    if (navigationStartedOnTabs && tabsFocused() && !degraded) openSearch();
  });
  // A held button steps tabs while the strip has focus (the base behaviour
  // Settings keeps) and page-jumps once the selection is down in the rows,
  // where fast travel through a long shelf is what a hold means.
  buttonNavigator.onNextContinuous([this, count] {
    if (navigationStartedOnTabs) {
      activeNav().selected = 0;
      stepTab(1);
    } else if (count > 0) {
      moveRingTo(ButtonNavigator::nextPageIndex(selectedEntry(), count, activeNav().pageRows()) + 1);
    }
  });
  buttonNavigator.onPreviousContinuous([this, count] {
    if (navigationStartedOnTabs) {
      activeNav().selected = 0;
      stepTab(-1);
    } else if (count > 0) {
      moveRingTo(ButtonNavigator::previousPageIndex(selectedEntry(), count, activeNav().pageRows()) + 1);
    }
  });
}

void LibraryListActivity::buildRows(UiScreen& screen) {
  auto& nav = activeNav();
  const int count = listCount();
  const bool authorGrouped = isAuthorSort(sortOrder);
  const bool grouped = !isRecentSort(sortOrder) && !kaftShelves();

  fui::ListProps props;
  props.count = static_cast<uint16_t>(count);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch | fui::InputLongPress;
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = 2;
  // Breathing room between rows; the dense theme default packs the two-line
  // rows edge-to-edge.
  props.rowGap = std::max<int16_t>(screen.theme().listRowGap, 6);
  props.headerUnderline = false;
  const bool themed = prepareThemedRows(props);  // theme rows: full width, no gap
  const fui::Rect body = screen.body();
  const Rect gridArea(body.x, body.y, body.width, body.height);
  // A series' own list gives every cell a third line, the book's read state.
  const bool valueLine = kaftShelves() && openSeries != 0;
  gridValueLine = valueLine;
  const int perPage = themed && gridView() ? GUI.bookGridPageSize(renderer, gridArea, valueLine) : 0;
  const bool grid = perPage > 0;
  // Cells in the first row of the theme's grid.
  int columns = 0;
  if (grid) {
    const int rowY = GUI.bookGridCell(renderer, gridArea, 0, valueLine).y;
    for (columns = 1; columns < perPage && GUI.bookGridCell(renderer, gridArea, columns, valueLine).y == rowY;
         ++columns) {
    }
    gridRowPitch = GUI.bookGridCell(renderer, gridArea, columns, valueLine).y - rowY;
  }
  gridColumns = columns;
  // The fixed-height estimate the viewport plans with: one page of the grid.
  if (grid) props.rowHeight = static_cast<int16_t>(std::max(1, body.height / perPage));
  const int previousTop = nav.top;
  syncTabListViewport(screen, props);
  if (grid) alignGridRow(props, perPage, columns, previousTop);

  // Keep room in the reusable window for a clipped trailing row.
  const size_t cap = grid ? static_cast<size_t>(perPage + columns)
                          : static_cast<size_t>(nav.visibleRows > 0 ? nav.visibleRows : 1) + 1;
  if (winTitles.size() < cap) winTitles.resize(cap);
  if (winAuthors.size() < cap) winAuthors.resize(cap);
  if (kaftShelves() && winValues.size() < cap) winValues.resize(cap);
  if (!groupsCollapsed && winHeaders.size() < cap) winHeaders.resize(cap);
  if (themed && winIcons.size() < cap) winIcons.resize(cap, UIIcon::None);
  // Covers: the visible rows' thumbs, checked on the card each build.
  const bool covers = themed && listCovers();
  const int coverPixels =
      !covers ? 0
              : UITheme::coverThumbPixels(grid ? GUI.bookGridThumbHeight(renderer, gridArea)
                                              : GUI.listCoverThumbHeight(renderer));
  winCoverPixels = coverPixels;
  if (covers && winCovers.size() < cap * STACK_COVERS) winCovers.resize(cap * STACK_COVERS);
  winCoverCount = 0;
  coverWork = false;
  coversMade = false;  // whatever was made is drawn by this build
  winItems.clear();
  if (winItems.capacity() < cap) winItems.reserve(cap);

  int rows = 0;
  int headers = 0;
  uint32_t previousInitial = 0;
  std::string rowFile;
  rowFile.reserve(128);
  // Capture this after syncTabListViewport(), which may clamp nav.top.
  const int windowStart = static_cast<int>(props.topIndex);
  winFirst = windowStart;
  for (int entry = windowStart; entry < count && rows < static_cast<int>(cap); entry++) {
    std::string& title = winTitles[static_cast<size_t>(rows)];
    std::string& author = winAuthors[static_cast<size_t>(rows)];
    fui::ListItem item;
    if (groupsCollapsed) {
      const int bookEntry = groupStarts[entry];
      if (authorGrouped) {
        rowTextFor(bookEntry, title, author);
        formatAuthorHeading(author, title);
      } else {
        formatInitialHeading(titleInitialFor(bookEntry), title);
      }
    } else {
      if (!rowTextFor(entry, title, author, &rowFile)) continue;
      if (openSeries != 0) addSeriesNumber(entry, title);
      uint32_t initial = 0;
      bool startsGroup = false;
      if (authorGrouped) {
        startsGroup = rows == 0 || author != winAuthors[static_cast<size_t>(rows - 1)];
      } else if (grouped) {
        initial = titleInitialFor(entry);
        startsGroup = rows == 0 || initial != previousInitial;
        previousInitial = initial;
      }
      if (startsGroup) {
        std::string& heading = winHeaders[static_cast<size_t>(headers++)];
        if (authorGrouped)
          formatAuthorHeading(author, heading);
        else
          formatInitialHeading(initial, heading);
        item.sectionHeading = heading.c_str();
      }
      if (!authorGrouped && !author.empty()) item.subtitle = author.c_str();
      if (kaftShelves()) {
        std::string& value = winValues[static_cast<size_t>(rows)];
        if (rowValueFor(entry, value)) item.value = value.c_str();
      }
    }

    item.label = title.c_str();
    // Group headings stay bare; every book row gets its file-type icon.
    const UIIcon fileIcon = !groupsCollapsed && !rowFile.empty() ? UITheme::getFileIcon(rowFile) : UIIcon::None;
    if (themed) {
      winIcons[static_cast<size_t>(rows)] = fileIcon;
    } else if (fileIcon != UIIcon::None) {
      item.icon = listIconFor(fileIcon, 32);
    }
    if (covers) {
      // A series stacks the covers of its first books; any other row has one.
      int stacked = 1;
      const SeriesBook* books = nullptr;
      if (seriesEntry(entry)) {
        int count = 0;
        books = booksOfSeries(filteredSeries[entry], count);
        stacked = std::clamp(count, 1, STACK_COVERS);
      }
      for (int k = 0; k < STACK_COVERS; k++) {
        WinCover& cover = winCovers[static_cast<size_t>(rows * STACK_COVERS + k)];
        cover.thumb.clear();
        cover.state = Cover::None;
        if (k >= stacked) continue;
        const bool found =
            !groupsCollapsed && (books ? pathForSortRow(books[k].row, cover.book) : pathForRow(entry, cover.book));
        if (found) cover.thumb = bookthumbs::thumbPath(cover.book, coverPixels);
        cover.state = Cover::Missing;
        if (!cover.thumb.empty()) cover.state = Storage.exists(cover.thumb.c_str()) ? Cover::Art : Cover::Pending;
        coverWork = coverWork || cover.state == Cover::Pending;
      }
      winCoverCount = (rows + 1) * STACK_COVERS;
    }
    item.actionValue = static_cast<int16_t>(entry);
    winItems.push_back(item);
    rows++;
  }

  props.items = winItems.data();
  props.itemsWindowFirst = static_cast<uint16_t>(windowStart);
  props.itemsWindowCount = static_cast<uint16_t>(winItems.size());
#if FREEINK_CAP_TOUCH
  configureSwipeDelete(screen, props);
#endif
  if (grid) {
    drawGrid(screen, props, body);
  } else {
    drawRows(screen, props, themed);
  }
#if defined(ENABLE_SERIAL_LOG) && LOG_LEVEL >= 2
  const int next = nav.drawnRows;
  LOG_DBG("LIB", "page tab=%d top=%d full=%d loaded=%d body=%d..%d next=%d title=%s", activeTabIndex, windowStart,
          nav.drawnRows, rows, body.y, body.bottom(),
          next < rows ? winItems[static_cast<size_t>(next)].actionValue : -1,
          next < rows ? winItems[static_cast<size_t>(next)].label : "<none>");
  LOG_DBG("LIB", "page first=%d title=%s", rows > 0 ? winItems[0].actionValue : -1,
          rows > 0 ? winItems[0].label : "<none>");
#endif
}

UIIcon LibraryListActivity::rowIcon(const int index) const {
  const int slot = index - winFirst;
  return slot >= 0 && slot < static_cast<int>(winIcons.size()) ? winIcons[static_cast<size_t>(slot)] : UIIcon::None;
}

Cover LibraryListActivity::rowCover(const int index, const char*& path) const {
  const int slot = (index - winFirst) * STACK_COVERS;
  if (slot < 0 || slot >= winCoverCount) return Cover::None;
  const WinCover& cover = winCovers[static_cast<size_t>(slot)];
  if (cover.state == Cover::Art) path = cover.thumb.c_str();
  return cover.state;
}

// A series on a shelf: the covers behind its first book's, and how many of its
// books the shelf holds.
void LibraryListActivity::rowStack(const int index, BaseTheme::ListRowSpec& spec) const {
  if (!seriesEntry(index)) return;
  spec.count = filteredSeriesCount[index];
  const int slot = (index - winFirst) * STACK_COVERS;
  if (slot < 0 || slot >= winCoverCount) return;
  spec.stacked = true;
  for (int k = 1; k < STACK_COVERS; k++) {
    const WinCover& cover = winCovers[static_cast<size_t>(slot + k)];
    spec.behind[k - 1] = {cover.state, cover.state == Cover::Art ? cover.thumb.c_str() : nullptr};
  }
}

// Unread and Finished show covers; Reading draws its own shelf.
bool LibraryListActivity::listCovers() const {
  return kaftShelves() && !readingTab() && !groupsCollapsed && GUI.listCoverThumbHeight(renderer) > 0;
}

bool LibraryListActivity::gridView() const {
  return listCovers() && SETTINGS.libraryView == CrossPointSettings::LIBRARY_VIEW_GRID && GUI.hasBookGrid();
}

int LibraryListActivity::swipeRows(const int travel) {
  const int columns = gridColumns.load();
  const int pitch = gridRowPitch.load();
  if (columns > 0 && pitch > 0) {
    // Rounded up: the last row of the library may be a short one.
    const int pageRows = std::max(1, (activeNav().inputPageRows() + columns - 1) / columns);
    return rowsForSwipeTravel(travel, pitch, pageRows) * columns;
  }
  return UiTabListActivity::swipeRows(travel);
}

// Button moves pull the viewport just far enough to show the selected row. A
// swipe moves it by books, which the list clamps short at the end
// (count - page), so it rounds to a row in the direction it moved.
void LibraryListActivity::alignGridRow(fui::ListProps& props, const int perPage, const int columns,
                                       const int previousTop) {
  auto& n = activeNav();
  const int count = listCount();
  const int pageRows = std::max(1, perPage / columns);
  const int lastTopRow = std::max(0, (count + columns - 1) / columns - pageRows);
  int row;
  if (n.followPending && props.selectedIndex >= 0) {
    const int selectedRow = props.selectedIndex / columns;
    row = std::clamp(previousTop / columns, std::max(0, selectedRow - pageRows + 1), selectedRow);
  } else if (props.topIndex > previousTop) {
    row = (props.topIndex + columns - 1) / columns;
  } else {
    row = props.topIndex / columns;
  }
  const int top = std::clamp(row, 0, lastTopRow) * columns;
  n.top = top;
  props.topIndex = static_cast<uint16_t>(top);
}

// The visible grid: one theme cell per book, each a tap / long-press target
// like a list row, then the next row cut off at the bottom to show there is
// more. Reports the full cells back to the nav, as the list does.
void LibraryListActivity::drawGrid(UiScreen& screen, const fui::ListProps& props, const fui::Rect& body) {
  auto& frame = screen.frame();
  const Rect area(body.x, body.y, body.width, body.height);
  const int top = props.topIndex;
  int drawn = 0;
  bool selectedDrawn = false;
  for (int i = 0; i < props.itemsWindowCount; ++i) {
    const fui::ListItem& item = props.items[i];
    const int index = props.itemsWindowFirst + i;
    const Rect cell = GUI.bookGridCell(renderer, area, index - top, gridValueLine);
    const int bottom = area.y + area.height;
    if (cell.y >= bottom) break;
    const bool partial = cell.y + cell.height > bottom;
    BaseTheme::ListRowSpec spec;
    spec.title = item.label;
    spec.description = item.subtitle;
    spec.value = item.value;
    spec.cover = rowCover(index, spec.coverPath);
    rowStack(index, spec);
    const bool selected = !partial && props.selectedIndex == index;
    selectedDrawn = selectedDrawn || selected;
    fui::State state = selected ? fui::StateSelected : fui::StateNormal;
    const fui::Rect hit{static_cast<int16_t>(cell.x), static_cast<int16_t>(cell.y), static_cast<int16_t>(cell.width),
                        static_cast<int16_t>(std::min(cell.height, bottom - cell.y))};
    if (partial) {
      // The cut-off row is never highlighted, and takes taps only when enough of it shows.
      if (hit.height >= UITheme::touchHeight(0))
        frame.hit(hit, props.action, item.actionValue, fui::InputTouch, state);
      const fui::Rect previousClip = frame.target().clipRect();
      frame.target().setClipRect(body);
      GUI.drawBookGridCell(renderer, cell, spec, false);
      frame.target().setClipRect(previousClip);
      continue;
    }
    frame.hit(hit, props.action, item.actionValue, props.inputMask, state);
    state = frame.stateFor(props.action, item.actionValue, state);
    const bool highlight = fui::hasState(state, fui::StateFocused) || fui::hasState(state, fui::StateActive) ||
                           (fui::hasState(state, fui::StateSelected) && !focusvis::hidden());
    GUI.drawBookGridCell(renderer, cell, spec, highlight);
    ++drawn;
  }
  if (props.nav) {
    props.nav->onListRendered(static_cast<uint16_t>(top), drawn, selectedDrawn);
    if (drawn > 0) props.nav->drawnCount = props.count;
  }
}

// Makes the first missing thumb of the visible rows. A book whose cover cannot
// be made gets an empty thumb file, so it shows "no cover" and is not parsed
// again on the next visit (out of memory is tried again on a later build).
// Input waits while the main task makes that one book's thumb. When none is left, the page redraws once with all
// of them. Under the render lock: the render task reads the card and these
// window entries.
void LibraryListActivity::makeNextListCover() {
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  const int pixels = winCoverPixels;
  for (int slot = 0; slot < winCoverCount; ++slot) {
    WinCover& cover = winCovers[static_cast<size_t>(slot)];
    if (cover.state != Cover::Pending) continue;
    const unsigned long start = millis();
    bookthumbs::Result result;
    const bool onCard = bookthumbs::makeOrMark(cover.book, cover.thumb, pixels, &result);
    LOG_INF("LIB", "list cover %d px: %lu ms (%s)", pixels, millis() - start, cover.book.c_str());
    cover.state = result == bookthumbs::Result::Made ? Cover::Art : Cover::Missing;
    // Redraw only for a thumb now on the card: one that could not be written
    // would be Pending again on that redraw, and redraw again.
    coversMade = coversMade || onCard;
    return;
  }
  coverWork = false;
  if (coversMade) {
    coversMade = false;
    lock.unlock();
    requestUpdate();
  }
}

void LibraryListActivity::formatInitialHeading(uint32_t initial, std::string& out) {
  out.clear();
  if (initial == 0) {
    out.push_back('#');
    return;
  }
  if (initial >= 'a' && initial <= 'z') initial -= 'a' - 'A';
  utf8AppendCodepoint(initial, out);
}

void LibraryListActivity::formatAuthorHeading(const std::string& author, std::string& out) const {
  out = author.empty() ? std::string(tr(STR_LIBRARY_UNKNOWN_AUTHOR)) : author;
  if (author.empty()) return;
  const size_t lastSpace = out.find_last_of(' ');
  if (lastSpace != std::string::npos && lastSpace + 1 < out.size()) {
    out = out.substr(lastSpace + 1) + ", " + out.substr(0, lastSpace);
  }
}

void LibraryListActivity::buildHeader(UiScreen& screen) {
  if (GUI.hasSegmentedHeader()) return;  // drawn by the theme in drawChrome()
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& theme = screen.theme();
  fui::HeaderProps header;
  header.title = headerTitle();
  header.titleText = theme.titleText;
  header.titleText.align = theme.headerTitleAlign;
  header.sidePadding = theme.headerSidePadding;
  header.minTouchSize = theme.minTouchSize;
  header.styles = theme.popup;
  if (header.styles.normal.border.kind == fui::PaintKind::None && theme.headerUnderline > 0) {
    header.styles.normal.border = fui::Paint::solid(fui::Color::Black);
    header.styles.normal.borderWidth = theme.headerUnderline;
  }
  header.trailingStyles = fui::plainStyles(fui::Paint::solid(fui::Color::Black));
  header.borderEdges = fui::EdgeBottom;
  // Same battery/clock band as every GUI.drawHeader screen; the header
  // heights are unified across themes, so the buttons derive from the band.
  GUI.applyHeaderStatus(renderer, header);
  if (mappedInput.hasTouch()) {
    header.leadingIcon = fui::bitmapFromIcon(icon_header_back_32);
    header.leadingAction = ACTION_BACK;
  }
  if (!degraded) {
    // Keep both touch actions together on the right; button boards reach
    // rebuild through the row options menu.
    header.trailingIcon = fui::bitmapFromIcon(icon_search_32);
    header.trailingAction = ACTION_SEARCH;
    if (mappedInput.hasTouch()) {
      header.trailingAdjacentIcon = fui::bitmapFromIcon(icon_refresh_cw_32);
      header.trailingAdjacentAction = ACTION_REBUILD;
    }
    // Vertical placement comes from applyHeaderStatus: buttons center on the
    // unified band.
  }
  const auto frameRect = screen.frame().screen();
  // Header and tabs share a screen-relative boundary, independent of bezel insets.
  const fui::Rect band = BaseTheme::headerBand(renderer,
                                               fui::Rect{frameRect.x, static_cast<int16_t>(metrics.topPadding),
                                                         frameRect.width, static_cast<int16_t>(metrics.headerHeight)},
                                               header);
  fui::header(screen.frame(), band, header);
  GUI.drawHeaderStatusRow(renderer, band);
}

void LibraryListActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // The position readout owns the line above the hints; rows must not overlap
  // it.
  constexpr int READOUT_GAP = 4;  // the list's fold sits just above the readout's line box
  // Themed rows run down to the tab bar and draw no readout.
  // Themed lists drop the "x/y books" readout; button boards keep the line for the hold help.
  const int16_t readoutReserved = GUI.hasRowList() && mappedInput.hasTouch()
                                      ? 0
                                      : static_cast<int16_t>(renderer.getLineHeight(SMALL_FONT_ID) + READOUT_GAP);
  const Rect area = UITheme::getContentArea(renderer);
  const auto bottomInset = static_cast<int16_t>(renderer.getScreenHeight() - area.y - area.height);
  buildHeader(screen);
  // Kaft: the title row is the plain header height (the segmented filter is
  // gone), and the bottom band takes the place of the tab bar.
  const bool kaft = kaftShelves();
  const int headerHeight = !kaft && themedFilterHeader() ? GUI.segmentedHeaderHeight(renderer) : metrics.headerHeight;
  // A series' own list has no shelf band: it runs to the bottom.
  const int band = openSeries != 0 ? 0 : GUI.segmentedFooterHeight(renderer);
  const int bottomSpace = kaft ? band + (mappedInput.hasTouch() ? 0 : metrics.buttonHintsHeight) : listBottomInset();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + headerHeight), 0,
                                                static_cast<int16_t>(bottomInset + bottomSpace + readoutReserved), 0});

  if (!degraded && !themedFilterHeader()) buildTabBar(screen);
  // The Reading shelf is drawn by drawKaftChrome(), not by rows.
  if (readingTab()) return;
  if (bookRowCount() == 0) {
    const char* message = tr(STR_LIBRARY_NO_RESULTS);
    if (filterFailed) {
      message = tr(STR_LIBRARY_SEARCH_UNAVAILABLE);
    } else if (kaft) {
      return;  // drawKaftChrome() draws the designed empty screen
    } else if (openedOnly() && index.bookCount() > 0) {
      message = tr(STR_LIBRARY_NO_OPENED);
    } else if (query.empty()) {
      message = tr(STR_LIBRARY_EMPTY);
    }
    screen.centeredText(message);
    return;
  }
  buildRows(screen);
}

// "12/69 books" at the bottom right: which book is selected, out of how many.
//
// NOT a page count. How many rows fit varies with the view (author headings
// consume band height), so a page total grows and shrinks as you scroll. The
// book position is stable by construction, and it answers the question the
// reader actually has: how far in am I, and how much is left.
void LibraryListActivity::drawPositionReadout() const {
  const int count = listCount();
  if (count <= 0) return;

  char buf[32];
  const char* positionFormat = groupsCollapsed ? tr(STR_LIBRARY_GROUP_POSITION) : tr(STR_LIBRARY_POSITION);
  snprintf(buf, sizeof(buf), positionFormat, selectedEntry() + 1, count);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getTextWidth(SMALL_FONT_ID, buf);
  // Bottom-right of the viewable area, clear of the bezel and rounded corner.
  const Rect area = UITheme::getContentArea(renderer);
  const int right = std::max(renderer.getScreenWidth() - area.x - area.width, bottomCornerClearance());
  const int x = renderer.getScreenWidth() - right - width - SIDE_PADDING;
  const int y = area.y + area.height - listBottomInset() - renderer.getLineHeight(SMALL_FONT_ID);
  renderer.drawText(SMALL_FONT_ID, x, y, buf, true);
}

bool LibraryListActivity::themedFilterHeader() const {
  return GUI.hasSegmentedHeader() && (!degraded || kaftShelves());
}

// Themes with a segmented header draw the title, actions and tabs themselves;
// taps are hit-tested against the rects they returned.
void LibraryListActivity::drawChrome() {
  if (kaftShelves()) {
    drawKaftChrome();
    return;
  }
  if (!GUI.hasSegmentedHeader()) return;  // the FreeInkUI header owns the band
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  if (!themedFilterHeader()) {
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, headerTitle(), nullptr, false);
    return;
  }
  const char* labels[TAB_SLOTS];
  for (int i = 0; i < TAB_SLOTS; i++) labels[i] = tabLabelFor(i);
  BaseTheme::SegmentedHeaderSpec spec;
  spec.title = headerTitle();
  spec.labels = labels;
  spec.count = TAB_SLOTS;
  spec.selected = activeTab();
  spec.focused = tabsFocused() && !focusvis::hidden() ? activeTab() : -1;
  spec.refresh = mappedInput.hasTouch();
  spec.search = true;
  spec.online = OPDS_STORE.hasServers();
  spec.back = !query.empty();  // leaves the search; tab roots have no back arrow
  GUI.drawSegmentedHeader(renderer, Rect{0, metrics.topPadding, width, GUI.segmentedHeaderHeight(renderer)}, spec,
                          headerHits);
}

bool LibraryListActivity::handleHeaderTap() {
  int x = 0;
  int y = 0;
  if (!themedFilterHeader() || !mappedInput.wasScreenTapped(x, y)) return false;
  const auto hit = [&](const Rect& r) {
    return r.width > 0 && x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
  };
  int action = -1;  // 0 refresh, 1 search, 2 online, 3.. segment
  {
    // The render task writes `headerHits` while it draws the header.
    RenderLock lock(*this);
    if (hit(headerHits.refresh)) action = 0;
    if (hit(headerHits.search)) action = 1;
    if (hit(headerHits.online)) action = 2;
    for (int i = 0; i < headerHits.count; i++) {
      if (hit(headerHits.segment[i])) action = 3 + i;
    }
  }
  if (action < 0) return false;
  haptic_feedback::touchAction();
  app.clearTapFlash();
#if FREEINK_CAP_TOUCH
  closeSwipeDelete();  // a revealed delete cell would outlive search or a rebuild
#endif
  if (action == 0) {
    promptRebuildIndex();
  } else if (action == 1) {
    openSearch();
  } else if (action == 2) {
    activityManager.goToBrowser();  // the server list
  } else {
    selectTab(action - 3, true);
  }
  return true;
}

const char* LibraryListActivity::headerTitle() const {
  if (!headerSearchTitle.empty()) return headerSearchTitle.c_str();
  return degraded ? tr(STR_LIBRARY_TITLE_UNSORTED) : tr(STR_LIBRARY);
}

void LibraryListActivity::drawHoldHelp() const {
  if (mappedInput.hasTouch() || groupsCollapsed) return;
  const char* help = nullptr;
  if (tabsFocused() && !degraded)
    help = tr(STR_LIBRARY_HOLD_SORT);
  else if (!tabsFocused() && isRecentSort(sortOrder) && listCount() > 0)
    help = tr(STR_LIBRARY_HOLD_OPTIONS);  // recent rows: hold opens the row menu
  else if (!tabsFocused() && deleteEligible() && listCount() > 0)
    help = tr(STR_HOLD_OPEN_TO_DELETE);
  else if (!tabsFocused() && groupable())
    help = tr(STR_LIBRARY_HOLD_GROUPS);
  if (!help) return;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int lineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const Rect area = UITheme::getContentArea(renderer);
  const int left = std::max(area.x, bottomCornerClearance());
  const int y = area.y + area.height - listBottomInset() - lineHeight;
  GUI.drawHelpText(renderer,
                   Rect{left + SIDE_PADDING, y, renderer.getScreenWidth() / 2 - left - SIDE_PADDING, lineHeight}, help);
}

// OptionPopup is a self-contained modal: it owns the whole frame (hints
// included) whenever it is up, mirroring the FileBrowser pattern.
void LibraryListActivity::render(RenderLock&& lock) {
  updateRequested = false;
  if (optionPopup.processRender(renderer, mappedInput)) return;
  UiTabListActivity::render(std::move(lock));
}

void LibraryListActivity::drawFooter() {
  if (kaftShelves()) {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    return;
  }
  if (!GUI.hasRowList()) drawPositionReadout();  // themed lists show no "x/y books"
  drawHoldHelp();                                 // button boards only

  const bool backGoesHome = tabsFocused() && !groupsCollapsed && query.empty();
  const char* backLabel = backGoesHome ? tr(STR_HOME) : tr(STR_BACK);
  const char* confirmLabel = groupsCollapsed ? tr(STR_SELECT) : tr(STR_OPEN);
  const bool canSearch = tabsFocused() && !degraded;
  const auto labels = mappedInput.mapLabels(backLabel, tabsFocused() ? tr(STR_TOGGLE) : confirmLabel,
                                            canSearch ? tr(STR_SEARCH) : tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

// --- Kaft Library home ------------------------------------------------------
// The Kaft home is the same list machinery with other chrome: a title row with
// three actions, the Reading / Unread / Finished shelves at the bottom, and the
// Reading shelf drawn by the theme instead of rows.

bool LibraryListActivity::kaftShelves() const { return GUI.hasLibraryHeader(); }

bool LibraryListActivity::isHomeActivity() const { return kaftShelves(); }

// The Home key and the swipe close an open sheet or series, and go to Reading from the other shelves.
bool LibraryListActivity::handleHomeGesture() {
  if (!kaftShelves()) return false;
  const bool covered = optionPopup.isActive() || openSeries != 0;
  if (!covered && readingTab()) return false;
  RenderLock lock(*this);
  optionPopup.dismiss();
  if (openSeries != 0) closeSeries();
  if (!covered) selectTab(READING_TAB, false);
  requestUpdate();
  return true;
}

bool LibraryListActivity::readingTab() const { return kaftShelves() && activeTabIndex == READING_TAB; }

bool LibraryListActivity::filterActive() const {
  return !query.empty() || (kaftShelves() && activeTabIndex != READING_TAB);
}

// Unread: indexed, not in the recent list, not finished. Finished: finished. Hidden books are on neither.
bool LibraryListActivity::onShelf(const std::string& path) const {
  if (HIDDEN_BOOKS.isHidden(path)) return false;
  const bool finished = READ_STATE.isFinished(path);
  if (activeTabIndex == FINISHED_TAB) return finished;
  if (finished) return false;
  for (const auto& book : RECENT_BOOKS.getBooks()) {
    if (book.path == path) return false;
  }
  return true;
}

// Reading: recent books whose file is still on the card and not finished. The
// progress caption reads the front book's cache, so it runs once per change.
void LibraryListActivity::refreshReading() {
  const auto& books = RECENT_BOOKS.getBooks();
  readingCount = 0;
  for (size_t i = 0; i < books.size() && readingCount < RecentBooksStore::MAX_RECENT_BOOKS; i++) {
    const RecentBook& book = books[i];
    if (RecentBooksStore::isMissing(book) || READ_STATE.isFinished(book.path) || HIDDEN_BOOKS.isHidden(book.path)) {
      continue;
    }
    readingIdx[readingCount++] = static_cast<uint8_t>(i);
  }
  if (readingFront >= readingCount) readingFront = 0;

  const std::string front = readingCount > 0 ? books[readingIdx[readingFront]].path : std::string();
  if (readingCount > 0) refreshReadingByline(front, books[readingIdx[readingFront]].author);
  if (front == progressPath) return;
  progressPath = front;
  progressText[0] = '\0';
  progressPercent = -1;
  if (front.empty()) return;
  // The cached page estimate needs one small read; the percent alone opens the
  // book's metadata cache, so it is only the fallback.
  int page = 0;
  int total = 0;
  if (loadBookPages(front, page, total)) {
    // One metric for both numbers: the percent of the same page estimate.
    progressPercent = page * 100 / total;
    snprintf(progressText, sizeof(progressText), tr(STR_PAGE_OF_PERCENT), page, total, progressPercent);
    return;
  }
  // No estimate cached yet (book not opened on this firmware): percent only.
  progressPercent = loadBookProgress(front);
  if (progressPercent >= 0) snprintf(progressText, sizeof(progressText), tr(STR_PERCENT_READ), progressPercent);
}

// The book's row in title order, or -1. One index read per book until it is found.
int LibraryListActivity::rowOfBook(const std::string& path) {
  if (!index.isOpen()) return -1;
  const size_t slash = path.find_last_of('/');
  const std::string file = slash == std::string::npos ? path : path.substr(slash + 1);
  std::string text;
  for (uint16_t row = 0; row < index.bookCount(); row++) {
    library::ClixRecord record{};
    const uint16_t ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, row);
    if (ordinal == 0xFFFF || !index.readRecord(ordinal, record) || record.nameLen != file.size()) continue;
    if (index.readPath(record, text) && text == path) return row;
  }
  return -1;
}

// "Power of the Stars 2 of 4 by Bryan Wilson" (Figma 107:11259) for a book of a
// series with more than one book on the device; otherwise empty, and the shelf
// shows the author. The index is searched once when the front book changes.
void LibraryListActivity::refreshReadingByline(const std::string& path, const std::string& author) {
  if (path == readingBylinePath) return;
  readingBylinePath = path;
  readingByline.clear();
  if (!index.isOpen()) return;
  if (!seriesCollected) collectSeries();
  if (seriesBookCount == 0) return;
  const int row = rowOfBook(path);
  library::ClixRecord record{};
  std::string series;
  std::optional<float> bookNumber;
  if (row < 0 ||
      !index.readRecord(index.ordinalForRow(library::SortOrder::TitleAsc, static_cast<uint16_t>(row)), record) ||
      !readBookSeries(record, series, bookNumber)) {
    return;
  }
  int total = 0;
  booksOfSeries(seriesHash(series), total);
  if (total < 2) return;
  char place[160];
  if (bookNumber) {
    char number[16];
    formatSeriesNumber(*bookNumber, number, sizeof(number));
    snprintf(place, sizeof(place), tr(STR_SERIES_PLACE), series.c_str(), number, total);
  } else {
    snprintf(place, sizeof(place), "%s", series.c_str());
  }
  if (author.empty()) {
    readingByline = place;
    return;
  }
  char line[256];
  snprintf(line, sizeof(line), tr(STR_SERIES_BY), place, author.c_str());
  readingByline = line;
}

// Kaft has no Home screen to make cover thumbs, so the shelf makes them for
// every Reading book (at most the 10 recents; the carousel can show any),
// once each. Until then the shelf shows a gray box, with a clock on the front cover.
std::vector<std::string> LibraryListActivity::failedShelfCovers;

bool LibraryListActivity::shelfCoverMissing(const RecentBook& book) const {
  if (RecentBooksStore::isMissing(book) || READ_STATE.isFinished(book.path) || HIDDEN_BOOKS.isHidden(book.path) ||
      !bookthumbs::hasCoverThumb(book.path)) {
    return false;
  }
  if (std::find(failedShelfCovers.begin(), failedShelfCovers.end(), book.path) != failedShelfCovers.end()) return false;
  const int height = GUI.readingShelfThumbHeight(renderer);
  return book.coverBmpPath.empty() || !Storage.exists(UITheme::getCoverThumbPath(book.coverBmpPath, height).c_str());
}

const RecentBook* LibraryListActivity::nextShelfCover(bool& shown) const {
  const auto& books = RECENT_BOOKS.getBooks();
  // The front, then its neighbours; the shelf shows two on each side.
  constexpr int SHOWN_SIDE = 2;
  for (int distance = 0; distance < readingCount; ++distance) {
    for (const int at : {readingFront + distance, readingFront - distance}) {
      if (at < 0 || at >= readingCount || readingIdx[at] >= books.size()) continue;
      const RecentBook& book = books[readingIdx[at]];
      if (!shelfCoverMissing(book)) continue;
      shown = readingTab() && distance <= SHOWN_SIDE;
      return &book;
    }
  }
  return nullptr;
}

// Called before the first frame, so the status line goes into it. No count:
// updating it would cost a refresh per cover.
void LibraryListActivity::startShelfCovers() {
  if (GUI.readingShelfThumbHeight(renderer) <= 0) return;
  bool shown = false;
  shelfCoverWork = nextShelfCover(shown) != nullptr;
  if (shown) {
    statusline::set(tr(STR_STATUS_MAKING_COVERS));
    shelfRedraw = true;
  }
}

// One book per call, under the render lock: the render task reads the card and
// the recent books. One book parser lives at a time; both exceed the stack
// budget.
void LibraryListActivity::makeNextShelfCover() {
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  bool shown = false;
  const RecentBook* next = nextShelfCover(shown);
  // The shown covers are done: one redraw brings them all in.
  if (shelfRedraw && !shown) {
    shelfRedraw = false;
    GUI.releaseReadingShelf();  // a cover just made may replace one still in memory
    statusline::clear();
    lock.unlock();
    requestUpdate();
    return;
  }
  if (!next) {
    shelfCoverWork = false;
    return;
  }

  // A copy: updateBook below changes the store's list.
  const RecentBook book = *next;
  const int pixels = UITheme::coverThumbPixels(GUI.readingShelfThumbHeight(renderer));
  const unsigned long start = millis();
  std::string coverBmpPath;
  bool made = false;
  if (FsHelpers::hasXtcExtension(book.path)) {
    const auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
    if (xtc) {
      coverBmpPath = xtc->getThumbBmpPath();
      made = Storage.exists(xtc->getThumbBmpPath(pixels).c_str()) || (xtc->load() && xtc->generateThumbBmp(pixels));
    }
  } else {
    const auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (epub) {
      coverBmpPath = epub->getThumbBmpPath();
      made = Storage.exists(epub->getThumbBmpPath(pixels).c_str()) ||
             (epub->load(false, true) ? epub->generateThumbBmp(pixels) : epub->generateThumbBmpFromSource(pixels));
    }
  }
  LOG_INF("LIB", "shelf cover %d px: %lu ms (%s)", pixels, millis() - start, book.path.c_str());
  if (made && coverBmpPath != book.coverBmpPath) {
    RECENT_BOOKS.updateBook(book.path, book.title, book.author, coverBmpPath);
  }
  // A book still missing its cover (failed, or out of memory) is skipped from
  // now on, or this would try it forever.
  const auto& books = RECENT_BOOKS.getBooks();
  const auto it = std::find_if(books.begin(), books.end(), [&](const RecentBook& b) { return b.path == book.path; });
  if (it != books.end() && shelfCoverMissing(*it)) {
    if (failedShelfCovers.size() >= RecentBooksStore::MAX_RECENT_BOOKS)
      failedShelfCovers.erase(failedShelfCovers.begin());
    failedShelfCovers.push_back(book.path);
  }
  shelfRedraw = shelfRedraw || shown;  // made or not: the clock goes
}

// The carousel runs from the most recent book (left) to the oldest; it stops at
// both ends.
void LibraryListActivity::cycleReading(const int step) {
  const int next = readingFront + step;
  if (next < 0 || next >= readingCount) return;
  {
    RenderLock lock(*this);  // the render task draws these
    readingFront = static_cast<uint8_t>(next);
    refreshReading();
  }
  requestUpdate();
}

void LibraryListActivity::openFrontBook() {
  const auto& books = RECENT_BOOKS.getBooks();
  if (readingCount == 0 || readingIdx[readingFront] >= books.size()) return;
  const std::string path = books[readingIdx[readingFront]].path;
  openBookByPath(path);
}

// Path of an index or recent row, as openSelectedBook resolves it.
bool LibraryListActivity::pathForRow(const int entry, std::string& path) {
  if (entry < pinnedCount()) {
    const RecentBook* book = storeBook(entry);
    if (!book) return false;
    path = book->path;
    return true;
  }
  return pathForSortRow(static_cast<uint16_t>(rowFor(entry)), path);
}

bool LibraryListActivity::pathForSortRow(const uint16_t row, std::string& path) {
  if (!index.isOpen()) return false;
  const uint16_t ordinal = index.ordinalForRow(sortOrder, row);
  library::ClixRecord record{};
  return ordinal != 0xFFFF && index.readRecord(ordinal, record) && index.readPath(record, path);
}

void LibraryListActivity::openBookSheet(const int entry) {
  if (seriesEntry(entry)) return;  // a series has no sheet; its books do
  std::string path;
  std::string title;
  std::string author;
  if (!pathForRow(entry, path) || !ownRowTextFor(entry, title, author)) return;
  showBookSheet(path, title, author);
}

void LibraryListActivity::openFrontBookSheet() {
  const auto& books = RECENT_BOOKS.getBooks();
  if (readingCount == 0 || readingIdx[readingFront] >= books.size()) return;
  const RecentBook& book = books[readingIdx[readingFront]];
  const std::string path = book.path;
  const std::string title = book.title;
  const std::string author = book.author;
  showBookSheet(path, title, author);
}

// The book sheet: read state, hiding, details, removal. The read-state option names the
// opposite of the book's state, so Finished offers Mark as unread. A book on the
// Reading shelf offers both: finished, or back to Unread.
void LibraryListActivity::showBookSheet(const std::string& path, const std::string& ownTitle,
                                        const std::string& author) {
  const std::string title = BOOK_TITLES.shown(path, ownTitle);
  enum class Action { Finished, Unread, AddToSeries, LeaveSeries, Hide, Details, Remove };
  const bool finished = READ_STATE.isFinished(path);
  bool reading = false;
  for (const RecentBook& book : RECENT_BOOKS.getBooks()) {
    if (book.path == path) {
      reading = !finished;
      break;
    }
  }
  const char* options[6];
  Action actions[6];
  int count = 0;
  if (finished) {
    options[count] = tr(STR_MARK_UNREAD);
    actions[count++] = Action::Unread;
  } else {
    options[count] = tr(STR_MARK_FINISHED);
    actions[count++] = Action::Finished;
    if (reading) {
      options[count] = tr(STR_MARK_UNREAD);
      actions[count++] = Action::Unread;
    }
  }
  if (index.isOpen()) {
    const bool inSeries = !bookSeriesName(path).empty();
    options[count] = inSeries ? tr(STR_REMOVE_FROM_SERIES) : tr(STR_ADD_TO_SERIES);
    actions[count++] = inSeries ? Action::LeaveSeries : Action::AddToSeries;
  }
  options[count] = tr(STR_HIDE_FROM_LIBRARY);
  actions[count++] = Action::Hide;
  options[count] = tr(STR_BOOK_DETAILS);
  actions[count++] = Action::Details;
  options[count] = tr(STR_REMOVE_FROM_DEVICE);
  actions[count++] = Action::Remove;
  app.clearTapFlash();
  optionPopup.show(title.c_str(), author.c_str(), options, count, 0,
                   [this, path, title, ownTitle, author, finished, actions, count](const int choice) {
                     swallowHeldReleases();
                     if (choice < 0 || choice >= count) return;
                     switch (actions[choice]) {
                       case Action::Unread:
                         // Back on the Unread tab; the place in the book is kept.
                         READ_STATE.markUnread(path);
                         if (finished) bookChanges::noteFinished(path, ownTitle, author, false);
                         RECENT_BOOKS.removeByPath(path);
                         refreshShelves();
                         break;
                       case Action::Finished:
                         READ_STATE.markFinished(path);
                         bookChanges::noteFinished(path, ownTitle, author, true);
                         refreshShelves();
                         break;
                       case Action::AddToSeries:
                         pickSeries(path);
                         break;
                       case Action::LeaveSeries:
                         leaveSeries(path);
                         break;
                       case Action::Hide:
                         HIDDEN_BOOKS.hide(path);
                         refreshShelves();
                         break;
                       case Action::Details:
                         openBookDetails(ownTitle, author, path);
                         break;
                       case Action::Remove:
                         promptDeleteBookByPath(path, title);
                         break;
                     }
                   });
  requestUpdate();
}

std::string LibraryListActivity::bookSeriesName(const std::string& path) {
  const int row = rowOfBook(path);
  library::ClixRecord record{};
  std::string series;
  std::optional<float> number;
  if (row < 0 ||
      !index.readRecord(index.ordinalForRow(library::SortOrder::TitleAsc, static_cast<uint16_t>(row)), record) ||
      !readBookSeries(record, series, number)) {
    return {};
  }
  return series;
}

void LibraryListActivity::setBookSeries(const std::string& path, const std::string& series, const float number) {
  BOOK_SERIES.set(path, series, number);
  refreshShelves();
}

// Taken out by hand: what the book itself says no longer counts either.
void LibraryListActivity::leaveSeries(const std::string& path) {
  BOOK_SERIES.set(path, "", 0);
  refreshShelves();
}

// "Add to series": a new one, or one on the device.
void LibraryListActivity::pickSeries(const std::string& path) {
  if (!seriesCollected) collectSeries();
  std::vector<std::string> names;
  for (int first = 0, count = 0; first < seriesBookCount; first += count) {
    const SeriesBook* books = booksOfSeries(seriesBooks[first].hash, count);
    library::ClixRecord record{};
    std::string series;
    std::optional<float> number;
    const uint16_t ordinal = index.ordinalForRow(library::SortOrder::TitleAsc, books[0].row);
    if (ordinal != 0xFFFF && index.readRecord(ordinal, record) && readBookSeries(record, series, number)) {
      names.push_back(std::move(series));
    }
  }
  std::sort(names.begin(), names.end(),
            [](const std::string& a, const std::string& b) { return library::fold(a) < library::fold(b); });
  names.insert(names.begin(), tr(STR_NEW_SERIES));
  optionPopup.show(StrId::STR_ADD_TO_SERIES, names, names.size() > 1 ? 0 : -1, [this, path, names](const int choice) {
    swallowHeldReleases();
    if (choice < 0 || choice >= static_cast<int>(names.size())) return;
    if (choice == 0) {
      nameNewSeries(path);
    } else {
      pickSeriesNumber(path, names[static_cast<size_t>(choice)]);
    }
  });
  requestUpdate();
}

void LibraryListActivity::nameNewSeries(const std::string& path) {
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_NEW_SERIES), "",
                                                           library::CLIX_SERIES_BYTES, InputType::Text);
  if (!keyboard) {
    LOG_ERR("LIB", "OOM: series keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, path](const ActivityResult& result) {
    swallowHeldReleases();
    if (result.isCancelled) return;
    std::string name = std::get<KeyboardResult>(result.data).text;
    name.erase(0, name.find_first_not_of(' '));
    name.erase(name.find_last_not_of(' ') + 1);
    if (!name.empty()) setBookSeries(path, name, 1);
  });
}

// "Which book is this?": the numbers no book of the series has yet. Without a
// gap the book goes at the end.
void LibraryListActivity::pickSeriesNumber(const std::string& path, const std::string& series) {
  // Bounds the list for a series with a stray high number, such as a year.
  constexpr int MAX_CHOICES = 50;
  int count = 0;
  const SeriesBook* books = booksOfSeries(seriesHash(series), count);
  int last = count;
  for (int i = 0; i < count; i++) {
    if (books[i].number > 0 && books[i].number < 1e6f) {
      last = std::max(last, static_cast<int>(books[i].number));
    }
  }
  const auto taken = [&](const int number) {
    return std::any_of(books, books + count,
                       [number](const SeriesBook& book) { return book.number == static_cast<float>(number); });
  };
  std::vector<int> numbers;
  for (int number = 1; number <= last && static_cast<int>(numbers.size()) < MAX_CHOICES - 1; number++) {
    if (!taken(number)) numbers.push_back(number);
  }
  numbers.push_back(last + 1);
  if (numbers.size() == 1) {
    setBookSeries(path, series, static_cast<float>(numbers[0]));
    return;
  }
  std::vector<std::string> labels;
  std::vector<const char*> options;
  labels.reserve(numbers.size());
  options.reserve(numbers.size());
  for (const int number : numbers) {
    char label[32];
    snprintf(label, sizeof(label), tr(STR_SERIES_BOOK_NUMBER), number);
    labels.emplace_back(label);
    options.push_back(labels.back().c_str());
  }
  optionPopup.show(series.c_str(), tr(STR_SERIES_WHICH_BOOK), options.data(), static_cast<int>(options.size()),
                   options.size() > 1 ? 0 : -1, [this, path, series, numbers](const int choice) {
                     swallowHeldReleases();
                     if (choice < 0 || choice >= static_cast<int>(numbers.size())) return;
                     setBookSeries(path, series, static_cast<float>(numbers[static_cast<size_t>(choice)]));
                   });
  requestUpdate();
}

void LibraryListActivity::openBookDetails(const std::string& ownTitle, const std::string& author,
                                          const std::string& path) {
  auto details = makeUniqueNoThrow<BookDetailsActivity>(renderer, mappedInput, path, ownTitle, author);
  if (!details) {
    LOG_ERR("LIB", "OOM: book details");
    return;
  }
  startActivityForResult(std::move(details), [this](const ActivityResult& result) {
    swallowHeldReleases();
    if (!result.isCancelled) refreshShelves();  // the title or the number changed
  });
}

void LibraryListActivity::openFrontlight() {
  app.clearTapFlash();
  activityManager.openControlPanel();
}

// Taps on the Kaft home: the title row's actions, the bottom band, the shelf.
// Other taps fall through to the rows.
bool LibraryListActivity::handleKaftInput() {
  if (readingTab()) {
    // Reading has nothing to scroll, so its sides change the light, as on a book's page.
    if (sideSwipe.handle(mappedInput, renderer)) return true;
    const auto swipe = mappedInput.wasSwipe();
    if (swipe == MappedInputManager::SwipeDir::Left) {
      cycleReading(1);
      return true;
    }
    if (swipe == MappedInputManager::SwipeDir::Right) {
      cycleReading(-1);
      return true;
    }
  }
  int x = 0;
  int y = 0;
  bool longPress = false;
  if (readingTab() && mappedInput.wasScreenLongPress(x, y)) {
    longPress = true;
  } else if (!mappedInput.wasScreenTapped(x, y)) {
    return false;
  }

  BaseTheme::LibraryHeaderLayout header;
  BaseTheme::SegmentedHeaderLayout footer;
  BaseTheme::ReadingShelfLayout shelf;
  {
    // The render task writes these while it draws the chrome.
    RenderLock lock(*this);
    header = libraryHits;
    footer = footerHits;
    shelf = shelfHits;
  }
  const auto hit = [x, y](const Rect& r) {
    return r.width > 0 && x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
  };
  if (longPress) {
    if (!hit(shelf.open)) return false;
    app.clearTapFlash();
    haptic_feedback::touchAction(true);
    openFrontBookSheet();
    return true;
  }
  if (hit(header.frontlight)) {
    openFrontlight();
    haptic_feedback::touchAction();
    return true;
  }
  if (hit(header.add)) {
    app.clearTapFlash();
    activityManager.goToFileTransfer();
    haptic_feedback::touchAction();
    return true;
  }
  if (hit(header.settings)) {
    app.clearTapFlash();
    activityManager.goToSettings();
    haptic_feedback::touchAction();
    return true;
  }
  for (int i = 0; i < footer.count; i++) {
    if (!hit(footer.segment[i])) continue;
    app.clearTapFlash();
    if (i != activeTab()) selectTab(i, false);
    haptic_feedback::touchAction();
    return true;
  }
  if (readingTab()) {
    if (hit(shelf.addLine)) {
      app.clearTapFlash();
      activityManager.goToFileTransfer();
      haptic_feedback::touchAction();
      return true;
    }
    if (hit(shelf.open)) {
      // Beside the front cover: bring that neighbour to the front.
      if (shelf.front.width > 0 && x >= shelf.front.x + shelf.front.width && readingFront + 1 < readingCount) {
        app.clearTapFlash();
        cycleReading(1);
      } else if (shelf.front.width > 0 && x < shelf.front.x && readingFront > 0) {
        app.clearTapFlash();
        cycleReading(-1);
      } else {
        openFrontBook();
      }
      haptic_feedback::touchAction();
      return true;
    }
  }
  return false;
}

// Buttons on the Kaft home. Reading: Left/Right (or Previous/Next) turn the
// shelf, Confirm opens the front book. Lists: Left/Right step the shelves, Back
// returns to Reading, Confirm opens the row. Rows move in navigateKaftRows().
bool LibraryListActivity::handleKaftButtons() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasLongPressed(Button::Confirm, LONG_PRESS_MS)) {
    if (readingTab()) {
      openFrontBookSheet();
    } else if (listCount() > 0) {
      openBookSheet(selectedEntry());
    }
    return true;
  }
  if (readingTab()) {
    if (mappedInput.wasReleased(Button::Left) || mappedInput.wasReleased(Button::NavPrevious)) {
      cycleReading(-1);
      return true;
    }
    if (mappedInput.wasReleased(Button::Right) || mappedInput.wasReleased(Button::NavNext)) {
      cycleReading(1);
      return true;
    }
    if (mappedInput.wasReleased(Button::Confirm)) {
      openFrontBook();
      return true;
    }
    // Reading is the root of the Library: Back has nowhere to go.
    return mappedInput.wasReleased(Button::Back);
  }
  if (openSeries != 0) {
    // Back (button, swipe or the header arrow) returns to the shelf; the series has no tabs.
    if (mappedInput.wasReleased(Button::Back)) {
      RenderLock lock(*this);
      closeSeries();
      return true;
    }
    if (mappedInput.wasReleased(Button::Left) || mappedInput.wasReleased(Button::Right)) return true;
  }
  if (mappedInput.wasReleased(Button::Left)) {
    stepTab(-1);
    return true;
  }
  if (mappedInput.wasReleased(Button::Right)) {
    stepTab(1);
    return true;
  }
  if (mappedInput.wasReleased(Button::Back)) {
    selectTab(READING_TAB, false);
    return true;
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (listCount() > 0) activateIndex(selectedEntry());
    return true;
  }
  return false;
}

// Previous and Next move through the rows of a list shelf. Ring 0, the old tab
// strip, is not used on Kaft.
void LibraryListActivity::navigateKaftRows() {
  const int count = listCount();
  if (count <= 0) return;
  buttonNavigator.onNextPress([this, count] { moveRingTo(ringPos() >= count ? 1 : ringPos() + 1); });
  buttonNavigator.onPreviousPress([this, count] { moveRingTo(ringPos() <= 1 ? count : ringPos() - 1); });
  buttonNavigator.onNextContinuous([this, count] {
    moveRingTo(ButtonNavigator::nextPageIndex(selectedEntry(), count, activeNav().pageRows()) + 1);
  });
  buttonNavigator.onPreviousContinuous([this, count] {
    moveRingTo(ButtonNavigator::previousPageIndex(selectedEntry(), count, activeNav().pageRows()) + 1);
  });
}

// Title row, bottom band and the Reading shelf, drawn before the rows. The rows
// keep clear of the band: buildScreen reserves it.
void LibraryListActivity::drawKaftChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int headerH = metrics.headerHeight;
  const Rect content = UITheme::getContentArea(renderer);
  const int footerH = GUI.segmentedFooterHeight(renderer);
  const int footerY = content.y + content.height - footerH;

  if (openSeries != 0) {
    // A series' own list (Figma 594:95356): back arrow, its name, "4 books".
    libraryHits = BaseTheme::LibraryHeaderLayout();
    footerHits = BaseTheme::SegmentedHeaderLayout();
    shelfHits = BaseTheme::ReadingShelfLayout();
    GUI.drawValueHeader(renderer, Rect{0, metrics.topPadding, width, headerH}, openSeriesName.c_str(),
                        openSeriesValue.c_str());
    return;
  }
  HeaderBackTapTarget::clear();  // the shelves have no back arrow
  GUI.drawLibraryHeader(renderer, Rect{0, metrics.topPadding, width, headerH}, KAFT_BRAND, !readingTab(), libraryHits);

  const char* labels[3] = {tr(STR_LIBRARY_TAB_READING), tr(STR_LIBRARY_TAB_UNREAD), tr(STR_LIBRARY_TAB_FINISHED)};
  BaseTheme::SegmentedHeaderSpec spec;
  spec.labels = labels;
  spec.count = 3;
  spec.selected = activeTab();
  spec.topDivider = !readingTab();  // Unread and Finished: the list runs up to the bar, as under the header
  GUI.drawSegmentedFooter(renderer, Rect{0, footerY, width, footerH}, spec, footerHits);

  if (!readingTab()) {
    shelfHits = BaseTheme::ReadingShelfLayout();
    if (bookRowCount() == 0 && !filterFailed) {
      const int top = metrics.topPadding + headerH;
      const bool unread = activeTab() == UNREAD_TAB;
      GUI.drawEmptyState(renderer, Rect{content.x, top, content.width, footerY - top},
                         unread ? BaseTheme::EmptyIcon::Unread : BaseTheme::EmptyIcon::Finished,
                         unread ? tr(STR_LIBRARY_NO_UNREAD) : tr(STR_LIBRARY_NO_FINISHED),
                         unread ? tr(STR_LIBRARY_NO_UNREAD_BODY) : tr(STR_LIBRARY_NO_FINISHED_BODY));
    }
    return;
  }
  const auto& books = RECENT_BOOKS.getBooks();
  BaseTheme::ReadingShelfSpec shelf;
  std::string frontTitle;
  const bool noBooks = !index.isOpen() ? books.empty() : index.bookCount() == 0;
  const size_t frontIdx = readingCount > 0 ? readingIdx[readingFront] : 0;
  if (noBooks) {
    shelf.mode = BaseTheme::ReadingShelfSpec::Mode::Welcome;
  } else if (readingCount == 0 || frontIdx >= books.size()) {
    shelf.mode = BaseTheme::ReadingShelfSpec::Mode::NothingReading;
  } else {
    // Without cover work left nothing is pending: that saves asking the card in every frame.
    const auto pending = [&](const RecentBook& book) { return shelfCoverWork && shelfCoverMissing(book); };
    shelf.front = &books[frontIdx];
    shelf.frontPending = pending(*shelf.front);
    frontTitle = BOOK_TITLES.shown(shelf.front->path, shelf.front->title);
    shelf.title = frontTitle.c_str();
    shelf.progressText = progressText[0] ? progressText : nullptr;
    shelf.byline = readingByline.empty() ? nullptr : readingByline.c_str();
    shelf.progress = progressPercent;
    for (int k = 1; k <= 2 && readingFront + k < readingCount; k++) {
      const RecentBook& book = books[readingIdx[readingFront + k]];
      shelf.rightPending[shelf.rightCount] = pending(book);
      shelf.right[shelf.rightCount++] = &book;
    }
    for (int k = 1; k <= 2 && readingFront - k >= 0; k++) {
      const RecentBook& book = books[readingIdx[readingFront - k]];
      shelf.leftPending[shelf.leftCount] = pending(book);
      shelf.left[shelf.leftCount++] = &book;
    }
  }
  const int shelfTop = metrics.topPadding + headerH;
  GUI.drawReadingShelf(renderer, Rect{content.x, shelfTop, content.width, footerY - shelfTop}, shelf, shelfHits);
}
