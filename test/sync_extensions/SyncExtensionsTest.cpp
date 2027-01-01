#include <ArduinoJson.h>
#include <HalClock.h>
#include <HalMemory.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <KOReaderDocumentId.h>
#include <KOReaderSyncClient.h>
#include <TrustedTime.h>

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "sync/BookChanges.h"
#include "sync/BookmarkSync.h"
#include "sync/ReadingSessionLog.h"
#include "sync/SyncEngine.h"
#include "sync/SyncRequest.h"
#include "util/BookmarkFile.h"
#include "util/BookmarkUtil.h"

// The KOSync progress client and document ids are replaced by fakes: the engine's sequencing is under test.
std::vector<std::string> progressFetches;
bool primaryProgressMissing = false;
KOReaderSyncClient::Error alternateResult = KOReaderSyncClient::OK;
int KOReaderSyncClient::lastHttpCode = 0;
KOReaderSyncClient::Error KOReaderSyncClient::getProgress(const std::string& documentHash, KOReaderProgress& out) {
  progressFetches.push_back(documentHash);
  const bool primary = documentHash == "binary-id";
  if (primary && primaryProgressMissing) return NOT_FOUND;
  if (!primary && alternateResult != OK) return alternateResult;
  out.progress = primary ? "/primary" : "/alternate";
  return OK;
}
KOReaderSyncClient::Error KOReaderSyncClient::updateProgress(const KOReaderProgress&) { return OK; }
std::string KOReaderDocumentId::calculate(const std::string& path) {
  return path == "/other.epub" ? "other-id" : "binary-id";
}
std::string KOReaderDocumentId::calculateFromFilename(const std::string&) { return "filename-id"; }

namespace {
constexpr const char* book = "/book.epub";
const std::string document(32, 'a');
std::vector<std::string> uploads;

std::string hexId(const std::string& xpath) {
  char hex[BookmarkUtil::SYNC_ID_HEX_SIZE];
  BookmarkUtil::formatSyncId(BookmarkUtil::syncId(xpath), hex);
  return hex;
}

BookmarkEntry bookmark(const std::string& xpath, const bool synced) {
  BookmarkEntry entry;
  entry.xpath = xpath;
  entry.percentage = 0.5f;
  entry.summary = "summary";
  entry.synced = synced;
  return entry;
}

size_t acceptedCount(const std::string& body) {
  JsonDocument doc;
  deserializeJson(doc, body);
  return doc["items"].size();
}

void localDeletionIsRemembered() {
  fake::reset();
  // Never synced: nothing to tell a server.
  assert(BookmarkFile::save(book, {bookmark("/unsynced", false)}));
  assert(BookmarkFile::save(book, {}));
  BookmarkFile::SyncState none;
  std::vector<BookmarkEntry> empty;
  BookmarkFile::load(book, empty, &none);
  assert(none.deleted.empty());

  // A renamed bookmark is saved without its synced flag; deleting it must still reach the server.
  assert(BookmarkFile::saveSynced(book, {bookmark("/kept", true), bookmark("/removed", true)}, "reader@server"));
  assert(BookmarkFile::save(book, {bookmark("/kept", true), bookmark("/removed", false)}));
  assert(BookmarkFile::save(book, {bookmark("/kept", true)}));

  std::vector<BookmarkEntry> bookmarks;
  BookmarkFile::SyncState state;
  assert(BookmarkFile::load(book, bookmarks, &state));
  assert(bookmarks.size() == 1 && bookmarks[0].synced);
  assert(state.deleted.size() == 1 && state.deleted[0] == BookmarkUtil::syncId("/removed"));
}

void bookmarksMerge() {
  fake::reset();
  uploads.clear();
  const std::string account = SyncRequest::account() + "#" + document;
  BookmarkEntry renamed = bookmark("/renamed-there", true);
  renamed.name = "old name";
  assert(
      BookmarkFile::saveSynced(book, {bookmark("/gone-here", true), bookmark("/gone-there", true), renamed}, account));
  BookmarkEntry added = bookmark("/new-here", false);
  added.name = "mine";
  added.visibleTextOffset = 77;
  added.hasVisibleTextOffset = true;
  assert(BookmarkFile::save(book, {added, bookmark("/gone-there", true), renamed}));

  fake::server = [](const std::string& method, const std::string& url, const std::string& body) -> std::string {
    assert(url.find("/api/v1/bookmarks/" + document) != std::string::npos);
    if (method == "PUT") {
      uploads.push_back(body);
      return "{\"accepted\":" + std::to_string(acceptedCount(body)) + "}";
    }
    if (url.find("cursor=0") != std::string::npos) {
      return "{\"sync_version\":2,\"cursor\":5,\"more\":true,\"items\":[{\"id\":\"" + hexId("/new-there") +
             "\",\"xpath\":\"/new-there\",\"percentage\":0.25,\"summary\":\" far  away \",\"si\":3,\"pc\":9,\"pp\":2,"
             "\"name\":\"theirs\",\"vo\":1234,\"deleted\":0},{\"id\":\"" +
             hexId("/renamed-there") +
             "\",\"xpath\":\"/renamed-there\",\"percentage\":0.5,\"name\":\"new name\","
             "\"deleted\":0},{\"id\":\"" +
             hexId("/other") + "\",\"xpath\":\"/mismatch\",\"percentage\":0.1,\"deleted\":0}]}";
    }
    assert(url.find("cursor=5") != std::string::npos);
    return "{\"cursor\":9,\"more\":false,\"items\":[{\"id\":\"" + hexId("/gone-there") + "\",\"deleted\":1}]}";
  };

  SyncRequest sync;
  assert(sync.ready());
  assert(bookmarkSync::run(sync, book, document));

  // The local deletion is uploaded before the new bookmark.
  assert(uploads.size() == 2);
  assert(uploads[0] == "{\"items\":[{\"id\":\"" + hexId("/gone-here") + "\",\"deleted\":1}]}");
  assert(uploads[1].find("\"xpath\":\"/new-here\"") != std::string::npos);
  assert(uploads[1].find("\"name\":\"mine\",\"vo\":77") != std::string::npos);
  assert(uploads[1].find("/gone-there") == std::string::npos);

  std::vector<BookmarkEntry> bookmarks;
  BookmarkFile::SyncState state;
  assert(BookmarkFile::load(book, bookmarks, &state));
  assert(state.deleted.empty() && state.account == account);
  assert(bookmarks.size() == 3);
  assert(bookmarks[0].xpath == "/new-there" && bookmarks[0].synced && bookmarks[0].summary == "far away");
  assert(bookmarks[0].computedSpineIndex == 3 && bookmarks[0].computedChapterProgress == 2);
  assert(bookmarks[0].name == "theirs" && bookmarks[0].hasVisibleTextOffset && bookmarks[0].visibleTextOffset == 1234);
  assert(bookmarks[1].xpath == "/new-here" && bookmarks[1].synced && bookmarks[1].name == "mine");
  // A rename made on another device arrives; a server item without a name would leave it alone.
  assert(bookmarks[2].xpath == "/renamed-there" && bookmarks[2].name == "new name");

  // A second sync has nothing left to upload.
  uploads.clear();
  fake::server = [](const std::string& method, const std::string&, const std::string&) -> std::string {
    assert(method == "GET");
    return "{\"sync_version\":2,\"cursor\":0,\"more\":false,\"items\":[]}";
  };
  assert(bookmarkSync::run(sync, book, document));

  // Another account has none of these bookmarks, so all of them are uploaded again.
  syncCredentials.username = "other";
  fake::server = [](const std::string& method, const std::string&, const std::string& body) -> std::string {
    if (method == "GET") return "{\"sync_version\":2,\"cursor\":0,\"more\":false,\"items\":[]}";
    uploads.push_back(body);
    return "{\"accepted\":" + std::to_string(acceptedCount(body)) + "}";
  };
  assert(bookmarkSync::run(sync, book, document));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 3);
  syncCredentials.username = "reader";
}

void engineGatesEveryUpload() {
  fake::reset();
  assert(BookmarkFile::save(book, {bookmark("/local", false)}));
  assert(readingSessionLog::append(document, book, "A \"quoted\" title", 1700000000, false, 600, 0, 0));
  syncCredentials.enabled = false;  // Sync Clippings off
  progressFetches.clear();

  // A server without the extensions is probed, receives nothing else, and still syncs progress.
  int requests = 0;
  fake::server = [&](const std::string& method, const std::string&, const std::string&) -> std::string {
    assert(method == "GET");
    ++requests;
    return "{\"items\":[]}";
  };
  syncEngine::Pull pull = syncEngine::pull(book, false);
  assert(requests == 1 && pull.extensionsSynced);
  assert(pull.documentHash == "binary-id" && pull.result == KOReaderSyncClient::OK);
  assert(pull.remote.progress == "/primary" && !pull.alternate);

  // A plain KOSync server gets the standard progress request and no extension request at all.
  syncCredentials.serverType = KOReaderServerType::KOSYNC;
  progressFetches.clear();
  pull = syncEngine::pull(book, false);
  assert(requests == 1);
  assert(progressFetches == std::vector<std::string>{"binary-id"} && pull.remote.progress == "/primary");
  syncCredentials.serverType = KOReaderServerType::CROSSPOINT;

  // Smart sync adopts the record stored under the other document id when the primary has none.
  primaryProgressMissing = true;
  pull = syncEngine::pull(book, true);
  assert(pull.result == KOReaderSyncClient::OK && pull.remote.progress == "/alternate" && !pull.alternate);
  // So do asking every time and Sync on sleep; what they upload goes under the primary id.
  pull = syncEngine::pull(book, false);
  assert(pull.documentHash == "binary-id" && pull.result == KOReaderSyncClient::OK);
  assert(pull.remote.progress == "/alternate" && !pull.alternate);
  // Nothing under either id.
  alternateResult = KOReaderSyncClient::NOT_FOUND;
  assert(syncEngine::pull(book, false).result == KOReaderSyncClient::NOT_FOUND);
  // A lost connection is not "no progress"; a server that refuses the other id is.
  alternateResult = KOReaderSyncClient::NETWORK_ERROR;
  assert(syncEngine::pull(book, false).result == KOReaderSyncClient::NETWORK_ERROR);
  alternateResult = KOReaderSyncClient::SERVER_ERROR;
  assert(syncEngine::pull(book, true).result == KOReaderSyncClient::NOT_FOUND);
  alternateResult = KOReaderSyncClient::OK;
  // With Filename chosen, the content id is the other one.
  syncCredentials.matchMethod = DocumentMatchMethod::FILENAME;
  pull = syncEngine::pull(book, false);
  assert(pull.documentHash == "filename-id" && pull.remote.progress == "/alternate");
  syncCredentials.matchMethod = DocumentMatchMethod::BINARY;
  primaryProgressMissing = false;
  pull = syncEngine::pull(book, true);
  assert(pull.remote.progress == "/primary" && pull.alternate && pull.alternate->progress == "/alternate");

  // A supporting server receives the bookmark and the session.
  uploads.clear();
  fake::server = [](const std::string& method, const std::string& url, const std::string& body) -> std::string {
    if (method == "GET") return "{\"sync_version\":2,\"cursor\":0,\"more\":false,\"items\":[]}";
    uploads.push_back(url);
    if (url.find("/stats/sessions") != std::string::npos) {
      return "{\"accepted_session_ids\":[\"1700000000-a0a1a2a3a4a5\"]}";
    }
    return "{\"accepted\":" + std::to_string(acceptedCount(body)) + "}";
  };
  assert(syncEngine::pull(book, false).extensionsSynced);
  assert(uploads.size() == 2);
  assert(uploads[0].find("/api/v1/bookmarks/") != std::string::npos);
  assert(uploads[1].find("/api/v1/stats/sessions") != std::string::npos);
  syncCredentials.enabled = true;
}

void sessionsUploadOnce() {
  fake::reset();
  uploads.clear();
  bool acknowledge = false;
  fake::server = [&](const std::string& method, const std::string& url, const std::string& body) -> std::string {
    assert(method == "PUT" && url == "https://sync.test/api/v1/stats/sessions");
    uploads.push_back(body);
    if (!acknowledge) return "{\"until\":1}";
    JsonDocument request;
    deserializeJson(request, body);
    JsonDocument response;
    for (JsonObjectConst item : request["items"].as<JsonArrayConst>()) {
      response["accepted_session_ids"].add(item["session_id"].as<std::string>());
    }
    std::string json;
    serializeJson(response, json);
    return json;
  };

  assert(!readingSessionLog::append("not-a-document", book, "Title", 1700000000, false, 60, 0, 10));
  assert(readingSessionLog::append(document, book, "A \"quoted\" title", 1700000000, false, 600, 100, 250));
  assert(readingSessionLog::append(document, book, "A \"quoted\" title", fake::now + 3600, false, 600, 250,
                                   300));  // wrong clock: kept, not uploaded
  for (int i = 1; i <= 21; ++i)
    assert(readingSessionLog::append(document, book, "A \"quoted\" title", 1700000000 + i * 1000, false, 30, 0, 0));

  // Path and title are stored escaped, and a path too long for one line is left out.
  const auto& log = fake::files["/.crosspoint/reading_sessions.jsonl"]->bytes;
  const std::string stored(log.begin(), log.end());
  assert(stored.find("\"title\":\"A \\\"quoted\\\" title\",\"path\":\"/book.epub\"}\n") != std::string::npos);
  assert(readingSessionLog::append(document, std::string(600, 'p'), "Long", 1700050000, false, 30, 0, 0));
  const std::string grown(log.begin(), log.end());
  assert(grown.find("\"title\":\"Long\"}\n") != std::string::npos && grown.find("ppp") == std::string::npos);

  SyncRequest sync;
  // A server that does not list the stored ids leaves everything queued.
  assert(!readingSessionLog::upload(sync));
  assert(uploads.size() == 1);

  uploads.clear();
  acknowledge = true;
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 2);
  JsonDocument first;
  deserializeJson(first, uploads[0]);
  assert(first["device_id"] == "crosspoint-reader" && first["items"].size() == 20);
  // Every request carries the reader's clock so the server can correct a clock that runs ahead.
  assert(first["device_time"] == fake::now);
  JsonDocument second;
  deserializeJson(second, uploads[1]);
  assert(second["device_time"] == fake::now);
  assert(first["items"][0]["session_id"] == "1700000000-a0a1a2a3a4a5");
  assert(first["items"][0]["document"] == document);
  assert(uploads[0].find("title") == std::string::npos && uploads[0].find("/book.epub") == std::string::npos);
  assert(first["items"][0]["started_at"] == 1700000000 && first["items"][0]["ended_at"] == 1700000600);
  assert(first["items"][0]["seconds"] == 600 && first["items"][0]["utc_offset_minutes"].is<int>());
  assert(acceptedCount(uploads[1]) == 3);

  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.empty());

  // Only sessions added since the last upload are sent.
  assert(readingSessionLog::append(document, book, "A \"quoted\" title", 1700100000, false, 45, 0, 0));
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);

  // A power cut left an unfinished line. The next session starts on its own line and is uploaded.
  auto& bytes = fake::files["/.crosspoint/reading_sessions.jsonl"]->bytes;
  const char cut[] = "{\"doc\":\"";
  bytes.insert(bytes.end(), cut, cut + sizeof(cut) - 1);
  assert(readingSessionLog::append(document, book, "After the cut", 1700200000, false, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);

  // An unfinished last line is not uploaded, and the upload position stays in front of it.
  bytes.insert(bytes.end(), cut, cut + sizeof(cut) - 1);
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.empty());
  assert(readingSessionLog::append(document, book, "After the cut", 1700300000, false, 45, 0, 0));
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);

  // A clock that was never set sends no reading of it.
  const int64_t savedNow = fake::now;
  fake::now = 0;
  assert(readingSessionLog::append(document, book, "Unset clock", 1700400000, false, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  fake::now = savedNow;
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);
  JsonDocument unset;
  assert(!deserializeJson(unset, uploads[0]) && !unset["device_time"].is<int64_t>());

  // Without a clock chip, sessions follow the trusted clock.
  assert(readingSessionLog::clockNow() == fake::now);
  // A chip holding a plausible date wins, as on the status bar; one that was never set does not.
  fake::chipNow = 1000;
  assert(readingSessionLog::clockNow() == fake::now);
  const int64_t chip = fake::now - 7200;  // trusted clock two hours ahead of the chip
  fake::chipNow = chip;
  assert(readingSessionLog::clockNow() == chip);
  // A session stamped while the trusted clock ran ahead still uploads, with the chip as device_time.
  assert(readingSessionLog::append(document, book, "Chip clock", fake::now - 600, true, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  fake::chipNow = 0;
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);
  JsonDocument chipped;
  assert(!deserializeJson(chipped, uploads[0]) && chipped["device_time"] == chip);
  const auto& marked = fake::files["/.crosspoint/reading_sessions.jsonl"]->bytes;
  assert(
      std::string(marked.begin(), marked.end()).find("\"title\":\"Chip clock\",\"path\":\"/book.epub\",\"clk\":1}") !=
      std::string::npos);

  // A chip ahead of a lagging trusted clock: its sessions are not taken for future ones.
  fake::chipNow = fake::now + 3600;
  assert(readingSessionLog::append(document, book, "Chip ahead", fake::now + 1800, true, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);
  JsonDocument ahead;
  assert(!deserializeJson(ahead, uploads[0]) && ahead["device_time"] == fake::now + 3600);

  // The mark follows the clock the start came from, not the chip's state when the session is saved.
  fake::chipNow = 0;
  assert(readingSessionLog::append(document, book, "Chip start", 1700450000, true, 45, 0, 0));
  const auto& carried = fake::files["/.crosspoint/reading_sessions.jsonl"]->bytes;
  assert(
      std::string(carried.begin(), carried.end()).find("\"title\":\"Chip start\",\"path\":\"/book.epub\",\"clk\":1}") !=
      std::string::npos);
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.size() == 1 && acceptedCount(uploads[0]) == 1);
  JsonDocument unread;
  assert(!deserializeJson(unread, uploads[0]) && !unread["device_time"].is<int64_t>());

  // A chip session ahead of the trusted clock waits while the chip can't be read, with
  // everything behind it, and goes once the chip answers again.
  assert(readingSessionLog::append(document, book, "Chip waits", fake::now + 1800, true, 45, 0, 0));
  assert(readingSessionLog::append(document, book, "Behind it", 1700460000, false, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  assert(uploads.empty());
  fake::chipNow = fake::now + 3600;
  assert(readingSessionLog::upload(sync));
  fake::chipNow = 0;
  assert(uploads.size() == 2 && acceptedCount(uploads[0]) == 1 && acceptedCount(uploads[1]) == 1);

  // Sessions from the two clocks go in separate batches, each with its own clock's reading.
  fake::chipNow = 0;
  assert(readingSessionLog::append(document, book, "Trusted clock", 1700500000, false, 45, 0, 0));
  fake::chipNow = chip;
  assert(readingSessionLog::append(document, book, "Chip clock", 1700600000, true, 45, 0, 0));
  uploads.clear();
  assert(readingSessionLog::upload(sync));
  fake::chipNow = 0;
  assert(uploads.size() == 2 && acceptedCount(uploads[0]) == 1 && acceptedCount(uploads[1]) == 1);
  JsonDocument trustedBatch;
  JsonDocument chipBatch;
  assert(!deserializeJson(trustedBatch, uploads[0]) && trustedBatch["device_time"] == fake::now);
  assert(!deserializeJson(chipBatch, uploads[1]) && chipBatch["device_time"] == chip);
  assert(trustedBatch["items"][0]["started_at"] == 1700500000 && chipBatch["items"][0]["started_at"] == 1700600000);
}

void nextBookGetsOnlyBookChanges() {
  fake::reset();
  std::vector<std::string> requests;
  fake::server = [&](const std::string& method, const std::string& url, const std::string&) -> std::string {
    requests.push_back(method + " " + url.substr(url.find("/api/v1/") + 8));
    return "{}";
  };
  syncCredentials.nextBook = true;
  syncCredentials.serverType = KOReaderServerType::OTHER;

  // It offers no bookmarks to ask after, so with nothing waiting there is no extra request.
  syncEngine::pull(book, false);
  assert(requests.empty());
  const std::vector<std::string> expected{"PUT documents", "PUT documents/binary-id/status"};
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncEngine::pull(book, false);
  assert(requests == expected && !bookChanges::pending());
  requests.clear();
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncEngine::sendBookChanges();
  assert(requests == expected && !bookChanges::pending());

  syncCredentials.nextBook = false;
  syncCredentials.serverType = KOReaderServerType::CROSSPOINT;
}

void bookChangesWaitAndArriveOnce() {
  fake::reset();
  std::vector<std::string> requests;
  bool fails = false;
  bool offered = true;
  fake::server = [&](const std::string& method, const std::string& url, const std::string& body) -> std::string {
    if (method == "GET") return offered ? "{\"sync_version\":2,\"items\":[]}" : "{\"items\":[]}";
    requests.push_back(url.substr(url.find("/api/v1/") + 8) + " " + body);
    return fails ? "not json" : "{}";
  };

  // Nothing is kept for a server that never takes it, or while signed out.
  syncCredentials.serverType = KOReaderServerType::KOSYNC;
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncCredentials.serverType = KOReaderServerType::CROSSPOINT;
  syncCredentials.signedIn = false;
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncCredentials.signedIn = true;
  assert(!bookChanges::pending() && !syncEngine::bookChangesPending());

  // One entry per book; a rating without a title keeps the title that is there.
  bookChanges::noteFinished(book, "Title", "Author", true);
  bookChanges::noteRating(book, "", "", 7);
  assert(syncEngine::bookChangesPending());
  syncCredentials.syncOnSleep = false;
  assert(bookChanges::pending() && !syncEngine::bookChangesPending());
  syncCredentials.syncOnSleep = true;

  // A server without the extensions gets nothing, and a failed request keeps the change.
  offered = false;
  syncEngine::sendBookChanges();
  assert(requests.empty() && bookChanges::pending());
  offered = true;
  fails = true;
  syncEngine::sendBookChanges();
  assert(bookChanges::pending());
  fails = false;
  requests.clear();
  syncEngine::sendBookChanges();
  assert((requests ==
          std::vector<std::string>{
              "documents {\"items\":[{\"document\":\"binary-id\",\"title\":\"Title\",\"authors\":\"Author\"}]}",
              "documents/binary-id/status {\"status\":\"finished\"}", "documents/binary-id/rating {\"rating\":3.5}"}));
  assert(!bookChanges::pending());

  // Undone before the sync: only the last word counts. Send book details off: no title.
  requests.clear();
  syncCredentials.sendMetadata = false;
  bookChanges::noteFinished(book, "Title", "Author", true);
  bookChanges::noteFinished(book, "Title", "Author", false);
  bookChanges::noteRating(book, "Title", "Author", 0);
  syncCredentials.sendMetadata = true;
  syncEngine::pull(book, false);
  assert((requests == std::vector<std::string>{"documents/binary-id/status {\"status\":null}",
                                               "documents/binary-id/rating {\"rating\":null}"}));

  // Turned off after the change was made: the kept title stays here.
  requests.clear();
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncCredentials.sendMetadata = false;
  syncEngine::sendBookChanges();
  syncCredentials.sendMetadata = true;
  assert(requests == std::vector<std::string>{"documents/binary-id/status {\"status\":\"finished\"}"});

  // Going online only for this ends after five sleeps, until something changes. A book's sync still sends it.
  bookChanges::noteFinished(book, "", "", true);
  for (int i = 0; i < 5; ++i) {
    assert(syncEngine::bookChangesPending());
    bookChanges::countTry();
  }
  assert(!syncEngine::bookChangesPending() && bookChanges::pending());
  bookChanges::noteRating(book, "", "", 2);
  assert(syncEngine::bookChangesPending());
  syncEngine::pull(book, false);
  assert(!bookChanges::pending());

  // A refused change is dropped and the books behind it still go out; any other failure keeps them all.
  const auto answers = fake::server;
  int refusal = 401;
  fake::server = [&](const std::string& method, const std::string& url, const std::string& body) {
    fake::status = url.ends_with("/rating") ? refusal : 200;
    return answers(method, url, body);
  };
  for (const int status : {401, 429, 500, 404}) {
    refusal = status;
    requests.clear();
    bookChanges::noteRating(book, "", "", 2);
    bookChanges::noteFinished("/other.epub", "", "", true);
    syncEngine::sendBookChanges();
    assert(bookChanges::pending() == (status != 404));
    assert(requests.size() == (status == 404 ? 2 : 1));
  }
  fake::status = 200;
  fake::server = answers;

  // Another account never receives them.
  requests.clear();
  bookChanges::noteFinished(book, "Title", "Author", true);
  syncCredentials.username = "someone";
  syncEngine::sendBookChanges();
  assert(requests.empty() && !bookChanges::pending());
  syncCredentials.username = "reader";
}

void summaryIsCutOnCharacterBoundary() {
  // 71 ASCII bytes and a two-byte character: a cut at 72 bytes would split it.
  assert(BookmarkUtil::sanitizeBookmarkSummary(std::string(71, 'a') + "\xC3\xA9").size() == 71);
  assert(BookmarkUtil::sanitizeBookmarkSummary(std::string(70, 'a') + "\xC3\xA9").size() == 72);
}
}  // namespace

int main() {
  fake::syncHeap = 100000;  // room for the heap transfer buffer and TLS
  localDeletionIsRemembered();
  bookmarksMerge();
  engineGatesEveryUpload();
  sessionsUploadOnce();
  nextBookGetsOnlyBookChanges();
  bookChangesWaitAndArriveOnce();
  summaryIsCutOnCharacterBoundary();
  puts("Sync extension tests passed");
}
