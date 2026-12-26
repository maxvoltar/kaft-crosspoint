#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>
#include <vector>

// Books kept out of the Library shelves, by card path. They stay on the card and in
// the file browser; Settings > Library > Hidden books lists them.
class HiddenBooksStore : public PersistableStore<HiddenBooksStore> {
 public:
  // Bounds the file and the in-memory list; the oldest entry is dropped first.
  static constexpr int MAX_HIDDEN_BOOKS = 200;

 private:
  std::vector<std::string> hidden;  // oldest first

  HiddenBooksStore() = default;
  ~HiddenBooksStore() = default;

  friend class PersistableStore<HiddenBooksStore>;

 public:
  static const char* getFilePath() { return "/.crosspoint/hidden.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  bool isHidden(const std::string& path) const;
  // Both persist on change (best effort; a failed save is logged).
  void hide(const std::string& path);
  void show(const std::string& path);
  // After a book file moves on the card.
  void updatePath(const std::string& oldPath, const std::string& newPath);

  const std::vector<std::string>& getBooks() const { return hidden; }
};

#define HIDDEN_BOOKS HiddenBooksStore::getInstance()
