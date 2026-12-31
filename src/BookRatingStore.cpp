#include "BookRatingStore.h"

#include <Logging.h>

#include <algorithm>
#include <cmath>

void BookRatingStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const Entry& entry : entries) {
    JsonObject obj = arr.add<JsonObject>();
    obj["path"] = entry.path;
    obj["rating"] = entry.halves / 2.0f;
  }
}

bool BookRatingStore::fromJson(JsonVariantConst doc) {
  // Tolerate a missing/invalid 'books' key (treat as empty list). A null JsonArray iterates zero times.
  entries.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  entries.reserve(std::min(arr.size(), static_cast<size_t>(MAX_BOOKS)));
  for (JsonVariantConst item : arr) {
    if (static_cast<int>(entries.size()) >= MAX_BOOKS) break;
    const char* path = item["path"] | "";
    const float rating = item["rating"] | 0.0f;
    if (path[0] == '\0' || !(rating >= 0.5f && rating <= STARS)) continue;
    entries.push_back({path, static_cast<uint8_t>(lroundf(rating * 2))});
  }

  LOG_DBG("RAT", "Book ratings loaded (%d)", static_cast<int>(entries.size()));
  return true;
}

void BookRatingStore::save(const std::string& path) const {
  if (!saveToFile()) {
    LOG_ERR("RAT", "Failed to persist the rating of %s", path.c_str());
  }
}

uint8_t BookRatingStore::get(const std::string& path) const {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  return it != entries.end() ? it->halves : 0;
}

void BookRatingStore::set(const std::string& path, const uint8_t halves) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  if (it == entries.end() && halves == 0) return;
  if (it != entries.end()) entries.erase(it);
  if (halves > 0) entries.push_back({path, std::min(halves, MAX_HALVES)});
  // Only one entry can be over the cap, and it is the oldest.
  if (static_cast<int>(entries.size()) > MAX_BOOKS) entries.erase(entries.begin());
  save(path);
}

void BookRatingStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  const auto it =
      std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == oldPath; });
  if (it == entries.end()) return;
  it->path = newPath;
  save(newPath);
}

uint8_t BookRatingStore::afterTap(const uint8_t halves, const int star) {
  const uint8_t whole = static_cast<uint8_t>(2 * (star + 1));
  if (halves == whole) return whole - 1;
  if (star == 0 && halves == 1) return 0;
  return whole;
}
