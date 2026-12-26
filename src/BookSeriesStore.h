#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>
#include <vector>

// Series the reader set by hand, by card path (the Library's book sheet: Add to series, Remove from
// series). They go before what the book's metadata or title says.
class BookSeriesStore : public PersistableStore<BookSeriesStore> {
 public:
  struct Entry {
    std::string path;
    std::string series;  // empty: taken out of the series the book names
    float number;
  };
  // Bounds the file and the in-memory list; the oldest entry is dropped first.
  static constexpr int MAX_BOOKS = 300;

 private:
  std::vector<Entry> entries;  // oldest first

  BookSeriesStore() = default;
  ~BookSeriesStore() = default;

  friend class PersistableStore<BookSeriesStore>;

  void save(const std::string& path) const;

 public:
  static const char* getFilePath() { return "/.crosspoint/series.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  bool empty() const { return entries.empty(); }
  // The entry of `path`, or nullptr when the book's own series counts. Valid until the next change.
  const Entry* find(const std::string& path) const;
  // These persist on change (best effort; a failed save is logged).
  void set(const std::string& path, const std::string& series, float number);
  void clear(const std::string& path);
  // After a book file moves on the card.
  void updatePath(const std::string& oldPath, const std::string& newPath);
};

#define BOOK_SERIES BookSeriesStore::getInstance()
