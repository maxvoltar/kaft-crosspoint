#include "BookSeriesStore.h"

#include <Logging.h>

#include <algorithm>

void BookSeriesStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const Entry& entry : entries) {
    JsonObject obj = arr.add<JsonObject>();
    obj["path"] = entry.path;
    obj["series"] = entry.series;
    if (!entry.series.empty()) obj["number"] = entry.number;
  }
}

bool BookSeriesStore::fromJson(JsonVariantConst doc) {
  // Tolerate a missing/invalid 'books' key (treat as empty list). A null JsonArray iterates zero times.
  entries.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  entries.reserve(std::min(arr.size(), static_cast<size_t>(MAX_BOOKS)));
  for (JsonVariantConst item : arr) {
    if (static_cast<int>(entries.size()) >= MAX_BOOKS) break;
    const char* path = item["path"] | "";
    if (path[0] == '\0') continue;
    entries.push_back({path, item["series"] | "", item["number"] | 1.0f});
  }

  LOG_DBG("SER", "Book series loaded (%d)", static_cast<int>(entries.size()));
  return true;
}

void BookSeriesStore::save(const std::string& path) const {
  if (!saveToFile()) {
    LOG_ERR("SER", "Failed to persist the series of %s", path.c_str());
  }
}

const BookSeriesStore::Entry* BookSeriesStore::find(const std::string& path) const {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  return it != entries.end() ? &*it : nullptr;
}

void BookSeriesStore::set(const std::string& path, const std::string& series, const float number) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  if (it != entries.end()) entries.erase(it);
  entries.push_back({path, series, number});
  // Only one entry can be over the cap, and it is the oldest.
  if (static_cast<int>(entries.size()) > MAX_BOOKS) entries.erase(entries.begin());
  save(path);
}

void BookSeriesStore::clear(const std::string& path) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  if (it == entries.end()) return;
  entries.erase(it);
  save(path);
}

void BookSeriesStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  const auto it =
      std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == oldPath; });
  if (it == entries.end()) return;
  it->path = newPath;
  save(newPath);
}
