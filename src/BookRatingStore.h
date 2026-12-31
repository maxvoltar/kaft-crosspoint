#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <cstdint>
#include <string>
#include <vector>

// The reader's own rating of a book, by card path: 1 to 10 half stars in memory, 0.5 to 5 in the
// file. A book without a rating has no entry, so "no rating" is never a value.
class BookRatingStore : public PersistableStore<BookRatingStore> {
 public:
  // Bounds the file and the in-memory list; the oldest entry is dropped first.
  static constexpr int MAX_BOOKS = 500;
  static constexpr int STARS = 5;
  static constexpr uint8_t MAX_HALVES = 2 * STARS;

 private:
  struct Entry {
    std::string path;
    uint8_t halves;
  };
  std::vector<Entry> entries;  // oldest first

  BookRatingStore() = default;
  ~BookRatingStore() = default;

  friend class PersistableStore<BookRatingStore>;

  void save(const std::string& path) const;

 public:
  static const char* getFilePath() { return "/.crosspoint/ratings.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  // Half stars, 0 = not rated.
  uint8_t get(const std::string& path) const;
  // These persist on change (best effort; a failed save is logged). 0 removes the rating.
  void set(const std::string& path, uint8_t halves);
  void clear(const std::string& path) { set(path, 0); }
  // After a book file moves on the card.
  void updatePath(const std::string& oldPath, const std::string& newPath);

  // The rating after a tap on star `star` (0..4): the whole star, and half of it on the next tap.
  // A tap on a half first star removes the rating.
  static uint8_t afterTap(uint8_t halves, int star);
  // The rating after a button press: half a star more, and none after five.
  static uint8_t afterPress(uint8_t halves) { return halves >= MAX_HALVES ? 0 : halves + 1; }
};

#define BOOK_RATINGS BookRatingStore::getInstance()
