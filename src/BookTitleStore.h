#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>
#include <vector>

// Titles the reader typed, by card path (Book details). Display only: the book file, the Library
// index, clippings and sync keep the book's own title.
class BookTitleStore : public PersistableStore<BookTitleStore> {
 public:
  // Bounds the file and the in-memory list; the oldest entry is dropped first.
  static constexpr int MAX_BOOKS = 300;

 private:
  struct Entry {
    std::string path;
    std::string title;
  };
  std::vector<Entry> entries;  // oldest first

  BookTitleStore() = default;
  ~BookTitleStore() = default;

  friend class PersistableStore<BookTitleStore>;

  void save(const std::string& path) const;

 public:
  static const char* getFilePath() { return "/.crosspoint/titles.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  bool empty() const { return entries.empty(); }
  // The typed title of `path`, or nullptr when the book's own counts. Valid until the next change.
  const std::string* find(const std::string& path) const;
  // The title to show for a book whose own title is `own`.
  std::string shown(const std::string& path, std::string own) const;
  // These persist on change (best effort; a failed save is logged).
  void set(const std::string& path, const std::string& title);
  void clear(const std::string& path);
  // After a book file moves on the card.
  void updatePath(const std::string& oldPath, const std::string& newPath);
};

#define BOOK_TITLES BookTitleStore::getInstance()
