#include "HiddenBooksStore.h"

#include <Logging.h>

#include <algorithm>

void HiddenBooksStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const auto& path : hidden) {
    arr.add(path);
  }
}

bool HiddenBooksStore::fromJson(JsonVariantConst doc) {
  // Tolerate a missing/invalid 'books' key (treat as empty list). A null JsonArray iterates zero times.
  hidden.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  hidden.reserve(std::min(arr.size(), static_cast<size_t>(MAX_HIDDEN_BOOKS)));
  for (JsonVariantConst item : arr) {
    if (static_cast<int>(hidden.size()) >= MAX_HIDDEN_BOOKS) break;
    const char* path = item | "";
    if (path[0] == '\0') continue;
    hidden.push_back(path);
  }

  LOG_DBG("HID", "Hidden books loaded (%d)", static_cast<int>(hidden.size()));
  return true;
}

bool HiddenBooksStore::isHidden(const std::string& path) const {
  return std::find(hidden.begin(), hidden.end(), path) != hidden.end();
}

void HiddenBooksStore::hide(const std::string& path) {
  if (isHidden(path)) return;
  hidden.push_back(path);
  // Only one entry can be over the cap, and it is the oldest.
  if (static_cast<int>(hidden.size()) > MAX_HIDDEN_BOOKS) hidden.erase(hidden.begin());
  if (!saveToFile()) {
    LOG_ERR("HID", "Failed to persist hidden book: %s", path.c_str());
  }
}

void HiddenBooksStore::show(const std::string& path) {
  auto it = std::find(hidden.begin(), hidden.end(), path);
  if (it == hidden.end()) return;
  hidden.erase(it);
  if (!saveToFile()) {
    LOG_ERR("HID", "Failed to persist shown book: %s", path.c_str());
  }
}

void HiddenBooksStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  auto it = std::find(hidden.begin(), hidden.end(), oldPath);
  if (it == hidden.end()) return;
  *it = newPath;
  if (!saveToFile()) {
    LOG_ERR("HID", "Failed to persist moved hidden book: %s", newPath.c_str());
  }
}
