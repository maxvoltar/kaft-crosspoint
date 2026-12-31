#include "BookChanges.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <Logging.h>
#include <PersistableStore.h>

#include "SyncEngine.h"
#include "SyncRequest.h"

namespace {
constexpr char PATH[] = "/.crosspoint/book_changes.json";
constexpr size_t MAX_BOOKS = 50;  // the oldest is dropped first
constexpr size_t MAX_PER_SYNC = 10;
constexpr int MAX_TRIES = 5;

bool accepted() { return KOREADER_STORE.isSignedIn() && KOREADER_STORE.getServerType() != KOReaderServerType::KOSYNC; }

// The waiting changes; none when they were made under another account.
JsonArray load(JsonDocument& doc) {
  const std::string account = SyncRequest::account();
  if (!PersistableStoreBase::readDocFromFile(PATH, doc) || account != (doc["account"] | "")) {
    doc.clear();
    doc["account"] = account;
  }
  return doc["books"].is<JsonArray>() ? doc["books"].as<JsonArray>() : doc["books"].to<JsonArray>();
}

template <typename Value>
void note(const std::string& bookPath, const std::string& title, const std::string& author, const char* key,
          const Value value) {
  if (!accepted()) return;
  // Identified now: the file may be moved or deleted before the next sync.
  const std::string document = syncEngine::documentId(bookPath);
  if (document.empty()) return;
  JsonDocument doc;
  JsonArray books = load(doc);
  JsonObject book;
  for (JsonObject entry : books) {
    if (document == (entry["document"] | "")) book = entry;
  }
  if (book.isNull()) {
    if (books.size() >= MAX_BOOKS) books.remove(0);
    book = books.add<JsonObject>();
    book["document"] = document;
  }
  if (!title.empty() && KOREADER_STORE.getSendMetadata()) {
    book["title"] = title;
    book["authors"] = author;
  }
  book[key] = value;
  doc.remove("tries");
  if (doc.overflowed() || !PersistableStoreBase::writeDocToFile(PATH, doc)) {
    LOG_ERR("BCH", "Failed to keep a change for the next sync");
  }
}

// False only when it is worth asking again. A refused change is dropped, as when an older server has no
// ratings: it would be refused each time and hold up the books behind it.
bool settle(SyncRequest& sync, const std::string& url, JsonDocument& request) {
  if (sync.send(url, request, true)) return true;
  const int status = sync.status();
  return status == 400 || status == 403 || status == 404 || status == 422;
}

bool sendBook(SyncRequest& sync, const JsonObjectConst book) {
  const std::string url = KOREADER_STORE.getBaseUrl() + "/api/v1/documents";
  const std::string document = book["document"] | "";
  JsonDocument request;
  if (book["title"].is<const char*>() && KOREADER_STORE.getSendMetadata()) {
    // First, so that a book the server has never seen can be matched. Only a help: its failure stops nothing.
    JsonObject item = request["items"].add<JsonObject>();
    item["document"] = document;
    item["title"] = book["title"];
    item["authors"] = book["authors"];
    sync.send(url, request, true);
    request.clear();
  }
  if (book["finished"].is<bool>()) {
    // null: the server goes back to telling the status from the place in the book.
    request["status"] = book["finished"].as<bool>() ? "finished" : nullptr;
    if (!settle(sync, url + "/" + document + "/status", request)) return false;
    request.clear();
  }
  if (book["rating"].is<float>()) {
    const float rating = book["rating"];
    if (rating > 0) {
      request["rating"] = rating;
    } else {
      request["rating"] = nullptr;
    }
    if (!settle(sync, url + "/" + document + "/rating", request)) return false;
  }
  return true;
}
}  // namespace

void bookChanges::noteFinished(const std::string& bookPath, const std::string& title, const std::string& author,
                               const bool finished) {
  note(bookPath, title, author, "finished", finished);
}

void bookChanges::noteRating(const std::string& bookPath, const std::string& title, const std::string& author,
                             const uint8_t halves) {
  note(bookPath, title, author, "rating", halves / 2.0f);
}

bool bookChanges::pending() { return accepted() && Storage.exists(PATH); }

bool bookChanges::worthTrying() {
  if (!pending()) return false;
  JsonDocument doc;
  load(doc);
  return (doc["tries"] | 0) < MAX_TRIES;
}

void bookChanges::countTry() {
  JsonDocument doc;
  load(doc);
  doc["tries"] = (doc["tries"] | 0) + 1;
  PersistableStoreBase::writeDocToFile(PATH, doc);
}

bool bookChanges::send(SyncRequest& sync) {
  if (!pending()) return true;
  JsonDocument doc;
  JsonArray books = load(doc);
  const size_t before = books.size();
  for (size_t i = 0; i < MAX_PER_SYNC && books.size() > 0 && sendBook(sync, books[0]); ++i) books.remove(0);
  LOG_INF("BCH", "Finished marks and ratings: %u of %u done", static_cast<unsigned>(before - books.size()),
          static_cast<unsigned>(before));
  if (books.size() == 0) return Storage.remove(PATH);
  if (books.size() != before) {
    doc.remove("tries");
    PersistableStoreBase::writeDocToFile(PATH, doc);
  }
  return false;
}
