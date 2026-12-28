#include "BookTitleStore.h"

#include <Logging.h>

#include <algorithm>
#include <utility>

void BookTitleStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const Entry& entry : entries) {
    JsonObject obj = arr.add<JsonObject>();
    obj["path"] = entry.path;
    obj["title"] = entry.title;
  }
}

bool BookTitleStore::fromJson(JsonVariantConst doc) {
  // Tolerate a missing/invalid 'books' key (treat as empty list). A null JsonArray iterates zero times.
  entries.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  entries.reserve(std::min(arr.size(), static_cast<size_t>(MAX_BOOKS)));
  for (JsonVariantConst item : arr) {
    if (static_cast<int>(entries.size()) >= MAX_BOOKS) break;
    const char* path = item["path"] | "";
    const char* title = item["title"] | "";
    if (path[0] == '\0' || title[0] == '\0') continue;
    entries.push_back({path, title});
  }

  LOG_DBG("TTL", "Book titles loaded (%d)", static_cast<int>(entries.size()));
  return true;
}

void BookTitleStore::save(const std::string& path) const {
  if (!saveToFile()) {
    LOG_ERR("TTL", "Failed to persist the title of %s", path.c_str());
  }
}

const std::string* BookTitleStore::find(const std::string& path) const {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  return it != entries.end() ? &it->title : nullptr;
}

std::string BookTitleStore::shown(const std::string& path, std::string own) const {
  const std::string* typed = find(path);
  return typed ? *typed : own;
}

void BookTitleStore::set(const std::string& path, const std::string& title) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  if (it != entries.end()) entries.erase(it);
  entries.push_back({path, title});
  // Only one entry can be over the cap, and it is the oldest.
  if (static_cast<int>(entries.size()) > MAX_BOOKS) entries.erase(entries.begin());
  save(path);
}

void BookTitleStore::clear(const std::string& path) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == path; });
  if (it == entries.end()) return;
  entries.erase(it);
  save(path);
}

void BookTitleStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  const auto it =
      std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.path == oldPath; });
  if (it == entries.end()) return;
  it->path = newPath;
  save(newPath);
}
