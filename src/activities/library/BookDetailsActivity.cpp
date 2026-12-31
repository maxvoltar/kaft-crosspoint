#include "BookDetailsActivity.h"

#include <Epub.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <LibraryText.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>

#include "BookNumberActivity.h"
#include "BookRatingStore.h"
#include "BookSeriesStore.h"
#include "BookTitleStore.h"
#include "ReadStateStore.h"
#include "RecentBooksStore.h"
#include "activities/reader/DictionaryDefinitionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/MaskIcon.h"
#include "components/ThemedRowList.h"
#include "components/UITheme.h"
#include "util/BookProgress.h"
#include "util/HtmlToPlainText.h"

namespace fui = freeink::ui;

namespace {
bool endsWithIgnoreCase(const std::string& s, const char* suffix) {
  const size_t n = strlen(suffix);
  if (s.size() < n) return false;
  for (size_t i = 0; i < n; ++i) {
    if (tolower(static_cast<unsigned char>(s[s.size() - n + i])) != suffix[i]) return false;
  }
  return true;
}

// "en", "en-US" or "EN_gb" -> the UI language list's own name for it ("English");
// a language the device has no name for shows as written.
std::string languageLabel(const std::string& tag) {
  size_t end = 0;
  while (end < tag.size() && tag[end] != '-' && tag[end] != '_') ++end;
  std::string primary = tag.substr(0, end);
  for (char& c : primary) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
  for (uint8_t i = 0; i < getLanguageCount(); ++i) {
    if (primary == LANGUAGE_CODES[i]) return LANGUAGE_NAMES[i];
  }
  return tag;
}

// A description as one paragraph, for its row.
std::string descriptionExcerpt(const std::string& description, const bool html) {
  constexpr size_t MAX_EXCERPT = 2400;
  constexpr char HEADING = '\x01';
  const std::string plain = html ? htmlToPlainText(description, HEADING) : description;
  std::string out;
  for (const char c : plain) {
    const bool blank = isspace(static_cast<unsigned char>(c)) || c == HEADING;
    if (!blank) {
      out += c;
    } else if (!out.empty() && out.back() != ' ') {
      out += ' ';
    }
    if (out.size() > MAX_EXCERPT) {
      out.resize(utf8SafeTruncateBuffer(out.c_str(), MAX_EXCERPT));
      break;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}
}  // namespace

BookDetailsActivity::BookDetailsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string path,
                                         std::string ownTitle, std::string author)
    : UiListActivity("BookDetails", renderer, mappedInput),
      path(std::move(path)),
      ownTitle(std::move(ownTitle)),
      title(BOOK_TITLES.shown(this->path, this->ownTitle)),
      author(std::move(author)) {}

void BookDetailsActivity::onEnter() {
  UiListActivity::onEnter();
  enableRowParts();
  nav.selected = 0;
  rating = BOOK_RATINGS.get(path);
  collect();
  requestUpdate();
}

// Gathers what is known about the book once, on the loop task: the title and author the Library already
// has, the read state, the file name, and the package data of an EPUB.
void BookDetailsActivity::collect() {
  rows.clear();
  rows.push_back({tr(STR_TITLE), title, false, {}, Row::Edit::Title});
  if (!author.empty()) rows.push_back({tr(STR_AUTHOR), author});

  // Reading = opened and not finished; Finished; Unread otherwise (as the Library's tabs).
  std::string status;
  if (READ_STATE.isFinished(path)) {
    status = tr(STR_LIBRARY_TAB_FINISHED);
  } else {
    bool opened = false;
    for (const RecentBook& book : RECENT_BOOKS.getBooks()) opened = opened || book.path == path;
    if (!opened) {
      status = tr(STR_LIBRARY_TAB_UNREAD);
    } else {
      // The same estimate as the Reading shelf.
      int percent = -1;
      int page = 0;
      int total = 0;
      if (loadBookPages(path, page, total) && total > 0) {
        percent = page * 100 / total;
      } else {
        percent = loadBookProgress(path);
      }
      char buf[40];
      if (percent >= 0) {
        snprintf(buf, sizeof(buf), tr(STR_BOOK_READING_PERCENT), percent);
        status = buf;
      } else {
        status = tr(STR_LIBRARY_TAB_READING);
      }
    }
  }
  rows.push_back({tr(STR_BOOK_STATUS), status});
  rows.push_back({tr(STR_BOOK_RATING), {}, false, {}, Row::Edit::Rating});

  const size_t slash = path.find_last_of('/');
  rows.push_back({tr(STR_BOOK_FILE_NAME), slash == std::string::npos ? path : path.substr(slash + 1)});

  // The same series as in the Library: set by hand, else the book's own, else named in its title.
  bool seriesAdded = false;
  const auto addSeries = [&](std::string name, std::optional<float> number, const std::string& bookTitle) {
    seriesAdded = true;
    if (const auto* set = BOOK_SERIES.find(path)) {
      name = set->series;
      number = set->number;
    } else if (name.find_first_not_of(" \t\r\n") == std::string::npos) {
      const auto named = library::seriesInTitle(bookTitle);
      if (!named) return;
      name = named->series;
      number = named->number;
    }
    if (name.empty()) return;
    series = name;
    rows.push_back({tr(STR_BOOK_SERIES), std::move(name)});
    // The book does not say how many books the series has, so only the position is shown.
    char buf[16];
    if (!number || !std::isfinite(*number)) {
      rows.push_back({tr(STR_BOOK_IN_SERIES), tr(STR_NOT_SET), true, {}, Row::Edit::Number});
      return;
    }
    if (*number == std::floor(*number)) {
      snprintf(buf, sizeof(buf), "%d", static_cast<int>(*number));
    } else {
      snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(*number));
    }
    rows.push_back({tr(STR_BOOK_IN_SERIES), buf, true, {}, Row::Edit::Number});
  };
  if (endsWithIgnoreCase(path, ".epub")) {
    if (auto epub = makeUniqueNoThrow<Epub>(path, "/.crosspoint")) {
      Epub::SyncMetadata meta;
      if (epub->loadSyncMetadata(meta, &description)) {
        if (!meta.language.empty()) rows.push_back({tr(STR_LANGUAGE), languageLabel(meta.language)});
        addSeries(meta.series, meta.seriesIndex, meta.title);
        if (!meta.isbn.empty()) rows.push_back({tr(STR_BOOK_ISBN), meta.isbn});
        if (!meta.asin.empty()) rows.push_back({tr(STR_BOOK_ASIN), meta.asin});
      }
    }
  }

  if (!seriesAdded) addSeries({}, std::nullopt, {});

  descriptionHtml = description.find('<') != std::string::npos || description.find('&') != std::string::npos;
  std::string excerpt = descriptionExcerpt(description, descriptionHtml);
  if (excerpt.empty()) {
    description.clear();
  } else {
    rows.push_back({tr(STR_BOOK_DESCRIPTION), {}, false, std::move(excerpt)});
  }

  bindItems();
}

void BookDetailsActivity::bindItems() {
  items.assign(rows.size(), fui::ListItem{});
  for (size_t i = 0; i < rows.size(); ++i) {
    items[i].label = rows[i].label;
    items[i].value = rows[i].value.c_str();
    if (!rows[i].excerpt.empty()) items[i].subtitle = rows[i].excerpt.c_str();
    items[i].actionValue = static_cast<int16_t>(i);
  }
}

void BookDetailsActivity::setRow(const Row::Edit edit, std::string value) {
  {
    RenderLock lock(*this);  // the render task reads the rows
    for (Row& row : rows) {
      if (row.edit == edit) row.value = value;
    }
    bindItems();
  }
  changed = true;
  requestUpdate();
}

// An empty title goes back to the book's own.
void BookDetailsActivity::editTitle() {
  constexpr size_t MAX_TITLE_BYTES = 200;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_TITLE), title, MAX_TITLE_BYTES,
                                                           InputType::Text);
  if (!keyboard) {
    LOG_ERR("BOOK", "OOM: title keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    std::string typed = std::get<KeyboardResult>(result.data).text;
    typed.erase(0, typed.find_first_not_of(' '));
    typed.erase(typed.find_last_not_of(' ') + 1);
    if (typed.empty()) typed = ownTitle;
    if (typed == title) return;
    if (typed == ownTitle) {
      BOOK_TITLES.clear(path);
    } else {
      BOOK_TITLES.set(path, typed);
    }
    title = typed;
    setRow(Row::Edit::Title, std::move(typed));
  });
}

void BookDetailsActivity::editNumber() {
  const auto row = std::find_if(rows.begin(), rows.end(), [](const Row& r) { return r.edit == Row::Edit::Number; });
  if (row == rows.end()) return;
  auto entry = makeUniqueNoThrow<BookNumberActivity>(renderer, mappedInput, row->value);
  if (!entry) {
    LOG_ERR("BOOK", "OOM: book number");
    return;
  }
  startActivityForResult(std::move(entry), [this](const ActivityResult& result) {
    if (result.isCancelled) return;
    const uint32_t number = std::get<IntervalResult>(result.data).value;
    BOOK_SERIES.set(path, series, static_cast<float>(number));
    setRow(Row::Edit::Number, std::to_string(number));
  });
}

void BookDetailsActivity::rowParts(const int index, BaseTheme::ListRowSpec& spec) const {
  if (chapters || index < 0 || index >= static_cast<int>(rows.size())) return;
  if (rows[index].edit == Row::Edit::Rating) spec.rating = rating;
}

void BookDetailsActivity::onRowPart(const int star) { setRating(BookRatingStore::afterTap(rating, star)); }

// Nothing else shows the rating, so the screen that opened this one has nothing to update.
void BookDetailsActivity::setRating(const uint8_t halves) {
  {
    RenderLock lock(*this);  // the render task reads it
    rating = halves;
  }
  BOOK_RATINGS.set(path, halves);
  requestUpdate();
}

void BookDetailsActivity::onBackButton() {
  ActivityResult result;
  result.isCancelled = !changed;
  setResult(std::move(result));
  finish();
}

// A title or number row opens its editor, the rating goes up by half a star. The description opens in
// full, in the text viewer the OPDS book page uses.
void BookDetailsActivity::activateIndex(const int index) {
  if (chapters || index < 0 || index >= static_cast<int>(rows.size())) return;
  if (rows[index].edit != Row::Edit::None) {
    app.clearTapFlash();
    if (rows[index].edit == Row::Edit::Title) {
      editTitle();
    } else if (rows[index].edit == Row::Edit::Rating) {
      setRating(BookRatingStore::afterPress(rating));  // Confirm only: a touch goes to the stars
    } else {
      editNumber();
    }
    return;
  }
  if (description.empty() || index != static_cast<int>(rows.size()) - 1) return;
  auto viewer =
      makeUniqueNoThrow<DictionaryDefinitionActivity>(renderer, mappedInput, title, description, descriptionHtml);
  if (!viewer) {
    LOG_ERR("BOOK", "OOM: description viewer");
    return;
  }
  startActivityForResult(std::move(viewer), nullptr);
}

UIIcon BookDetailsActivity::rowTrailingIcon(const int index) const {
  if (chapters || index < 0 || index >= static_cast<int>(rows.size())) return UIIcon::None;
  const Row::Edit edit = rows[index].edit;
  return edit == Row::Edit::Title || edit == Row::Edit::Number ? UIIcon::NextTertiary : UIIcon::None;
}

// The description shows in full, or as much as one screen holds; a tap opens the rest.
uint8_t BookDetailsActivity::rowSubtitleLines() const {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const int room = safe.height - GUI.tallSegmentedHeaderHeight(renderer) - designToLogical(renderer, 72);
  return static_cast<uint8_t>(std::clamp(room / designToLogical(renderer, 20), 2, 60));
}

const char* BookDetailsActivity::headerTitle() const { return tr(STR_BOOK_DETAILS); }

UIIcon BookDetailsActivity::rowIcon(const int index) const {
  if (chapters) return UIIcon::None;  // chapter rows share these indexes
  return index >= 0 && index < static_cast<int>(rows.size()) && rows[index].inSeries ? UIIcon::BookInSeries
                                                                                     : UIIcon::None;
}

int BookDetailsActivity::listCount() const {
  if (!chapters) return static_cast<int>(rows.size());
  return epub ? epub->getTocItemsCount() : 0;
}

// Switches tab. Opening the tab loads the book (building its cache if it has none), which gives the chapter list.
void BookDetailsActivity::showChapters(const bool show) {
  if (show == chapters) return;
  if (show && !epubTried) {
    epubTried = true;
    if (endsWithIgnoreCase(path, ".epub")) {
      // Loaded outside the render lock (it can take a while); only the hand-over is locked.
      std::shared_ptr<Epub> book;
      if (auto made = makeUniqueNoThrow<Epub>(path, "/.crosspoint")) {
        if (made->load(true, true)) book = std::shared_ptr<Epub>(made.release());
      }
      RenderLock lock(*this);
      epub = std::move(book);
      chapters = show;
      app.clearTapFlash();
      requestUpdate();
      return;
    }
  }
  RenderLock lock(*this);
  chapters = show;
  app.clearTapFlash();
  requestUpdate();
}

bool BookDetailsActivity::handleCustomInput() {
  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return false;
  BaseTheme::SegmentedHeaderLayout hits;
  {
    RenderLock lock(*this);  // the render task writes these while it draws the header
    hits = headerHits;
  }
  for (int i = 0; i < hits.count; i++) {
    const Rect& r = hits.segment[i];
    if (x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height) {
      showChapters(i == 1);
      return true;
    }
  }
  return false;
}

// The header: title row with the back button, and the Information / Chapters control under it.
void BookDetailsActivity::drawChrome() {
  const char* labels[2] = {tr(STR_BOOK_INFORMATION), tr(STR_CHAPTERS)};
  BaseTheme::SegmentedHeaderSpec spec;
  spec.title = tr(STR_BOOK_DETAILS);
  spec.labels = labels;
  spec.count = 2;
  spec.selected = chapters ? 1 : 0;
  spec.back = true;
  spec.tall = true;
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawSegmentedHeader(
      renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), GUI.tallSegmentedHeaderHeight(renderer)}, spec,
      headerHits);
}

void BookDetailsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  screen.setContentMarginFromScreen(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + GUI.tallSegmentedHeaderHeight(renderer)), 0,
                  static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), 0});

  fui::ListProps props;
  const bool themed = prepareThemedRows(props);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  if (!chapters) {
    props.items = items.data();
    props.count = static_cast<uint16_t>(items.size());
    syncListViewport(screen, props);
    drawRows(screen, props, themed);
    return;
  }

  if (listCount() == 0) {
    screen.centeredText(tr(STR_NO_CHAPTERS), screen.theme().bodyText);
    return;
  }
  props.count = static_cast<uint16_t>(listCount());
  syncListViewport(screen, props);
  window.refresh(renderer, *epub, activeNav().top, -1);
  props.items = window.items;
  props.itemsWindowFirst = static_cast<uint16_t>(window.start);
  drawRows(screen, props, themed);
}
