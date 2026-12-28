#include "BookNames.h"

#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <utility>

#include "BookTitleStore.h"

namespace {
std::string fileTitle(const std::string& path) {
  const size_t slash = path.rfind('/');
  std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  const size_t dot = name.rfind('.');
  if (dot != std::string::npos && dot > 0) name.resize(dot);
  return name;
}
}  // namespace

// As the Library index has them, without the titles the reader typed.
static std::vector<BookName> ownBookNames(const std::vector<std::string>& paths, const bool useIndex) {
  constexpr size_t BATCH = library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS;
  std::vector<BookName> names(paths.size());
  for (size_t i = 0; i < paths.size(); ++i) names[i].title = fileTitle(paths[i]);
  if (!useIndex || paths.empty()) return names;

  // Open only for this call; too large for the render task's stack.
  auto index = makeUniqueNoThrow<library::LibraryIndexFile>();
  if (!index) {
    LOG_ERR("NAMES", "OOM: library index");
    return names;
  }
  if (!index->open(library::libraryIndexPath())) return names;

  for (size_t base = 0; base < paths.size(); base += BATCH) {
    const size_t count = std::min(BATCH, paths.size() - base);
    library::BookIdentity books[BATCH];
    uint16_t rows[BATCH];
    for (size_t i = 0; i < count; ++i) {
      const std::string& path = paths[base + i];
      books[i].pathHash = library::clixPathHash(path.data(), path.size());
      books[i].fileSize = 0;  // unknown: the hash decides
    }
    if (!index->recentRowsFor(books, count, rows)) return names;
    for (size_t i = 0; i < count; ++i) {
      library::ClixRecord record{};
      const uint16_t ordinal =
          rows[i] == 0xFFFF ? 0xFFFF : index->ordinalForRow(library::SortOrder::RecentAsc, rows[i]);
      if (ordinal == 0xFFFF || !index->readRecord(ordinal, record)) continue;
      BookName& name = names[base + i];
      std::string title;
      if (index->readTitle(record, title) && !title.empty()) name.title = std::move(title);
      if (!index->readAuthor(record, name.author)) name.author.clear();
    }
  }
  return names;
}

std::vector<BookName> lookUpBookNames(const std::vector<std::string>& paths, const bool useIndex) {
  auto names = ownBookNames(paths, useIndex);
  for (size_t i = 0; i < paths.size(); ++i) names[i].title = BOOK_TITLES.shown(paths[i], std::move(names[i].title));
  return names;
}
