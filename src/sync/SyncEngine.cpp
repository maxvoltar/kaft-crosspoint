#include "SyncEngine.h"

#include <KOReaderCredentialStore.h>
#include <KOReaderDocumentId.h>
#include <Logging.h>

#include <utility>

#include "BookChanges.h"
#include "BookmarkSync.h"
#include "ReadingSessionLog.h"
#include "SyncRequest.h"
#include "clippings/ClippingSync.h"

namespace {
std::string documentIdFor(const std::string& bookPath, const DocumentMatchMethod method) {
  return method == DocumentMatchMethod::FILENAME ? KOReaderDocumentId::calculateFromFilename(bookPath)
                                                 : KOReaderDocumentId::calculate(bookPath);
}

bool offersExtensions(SyncRequest& sync, const std::string& documentHash) {
  return sync.supportsDeltaSync(KOREADER_STORE.getBaseUrl() + "/api/v1/bookmarks/" + documentHash +
                                "?cursor=0&limit=1");
}

// Returns false only when clipping sync is enabled and failed.
bool syncExtensions(const std::string& bookPath, const std::string& documentHash) {
  // Gate before allocating buffers or contacting the server.
  const bool clippings = KOREADER_STORE.getSyncClippings() && KOREADER_STORE.offersClippings();
  const bool extensions = KOREADER_STORE.getServerType() != KOReaderServerType::KOSYNC;
  const bool onlyBookChanges = KOREADER_STORE.offersOnlyBookChanges();
  if (!clippings && (!extensions || (onlyBookChanges && !bookChanges::pending()))) return true;

  SyncRequest sync;
  if (!KOREADER_STORE.isSignedIn() || !sync.ready()) {
    LOG_ERR("SYNC", "Sync extensions skipped: no credentials or insufficient heap");
    return !clippings;
  }

  const bool clippingsSynced = !clippings || clippingSync::run(sync, bookPath, documentHash);

  if (onlyBookChanges) {
    if (!bookChanges::send(sync)) LOG_ERR("SYNC", "Finished marks and ratings not all sent");
    return clippingsSynced;
  }

  // Probe first: a server that does not offer the extensions must never receive this data.
  const bool offered = extensions && offersExtensions(sync, documentHash);
  LOG_INF("SYNC", "Extensions: clippings=%d offered=%d", clippingsSynced, offered);
  if (offered) {
    if (!bookmarkSync::run(sync, bookPath, documentHash)) LOG_ERR("SYNC", "Bookmark sync failed");
    if (!readingSessionLog::upload(sync)) LOG_ERR("SYNC", "Reading session upload failed");
    if (!bookChanges::send(sync)) LOG_ERR("SYNC", "Finished marks and ratings not all sent");
    LOG_INF("SYNC", "Bookmarks, reading sessions, finished marks and ratings done");
  }
  return clippingsSynced;
}
}  // namespace

std::string syncEngine::documentId(const std::string& bookPath) {
  return documentIdFor(bookPath, KOREADER_STORE.getMatchMethod());
}

syncEngine::Pull syncEngine::pull(const std::string& bookPath, const bool smartSync) {
  Pull pull;
  const DocumentMatchMethod method = KOREADER_STORE.getMatchMethod();
  pull.documentHash = documentIdFor(bookPath, method);
  if (pull.documentHash.empty()) return pull;

  pull.extensionsSynced = syncExtensions(bookPath, pull.documentHash);
  if (!pull.extensionsSynced) return pull;

  pull.result = KOReaderSyncClient::getProgress(pull.documentHash, pull.remote);
  LOG_DBG("SYNC", "Remote progress: result=%d http=%d doc=%s", pull.result, KOReaderSyncClient::lastHttpCode,
          pull.documentHash.c_str());

  if (smartSync || pull.result == KOReaderSyncClient::NOT_FOUND) {
    // The same book may have been synced under the other match method: by another device, or
    // by this one before the setting changed.
    const std::string alternateHash =
        documentIdFor(bookPath, method == DocumentMatchMethod::FILENAME ? DocumentMatchMethod::BINARY
                                                                        : DocumentMatchMethod::FILENAME);
    KOReaderProgress alternate;
    if (!alternateHash.empty() && alternateHash != pull.documentHash) {
      const KOReaderSyncClient::Error result = KOReaderSyncClient::getProgress(alternateHash, alternate);
      if (pull.result != KOReaderSyncClient::NOT_FOUND) {
        if (result == KOReaderSyncClient::OK) pull.alternate = std::move(alternate);
      } else if (result == KOReaderSyncClient::OK) {
        pull.remote = std::move(alternate);
        pull.result = KOReaderSyncClient::OK;
      } else if (result == KOReaderSyncClient::NETWORK_ERROR || result == KOReaderSyncClient::LOW_MEMORY) {
        // Never asked: "no progress" here would let an older place be uploaded. Other errors
        // are ignored, as some servers refuse ids they don't know.
        pull.result = result;
      }
    }
  }
  return pull;
}

bool syncEngine::bookChangesPending() { return KOREADER_STORE.getSyncOnSleep() && bookChanges::worthTrying(); }

void syncEngine::sendBookChanges() {
  SyncRequest sync;
  if (!sync.ready()) {
    LOG_ERR("SYNC", "Finished marks and ratings not sent: insufficient heap");
    return;
  }
  // The probe is not about a book here; any id will do.
  if (KOREADER_STORE.offersOnlyBookChanges() || offersExtensions(sync, std::string(32, '0'))) bookChanges::send(sync);
}

KOReaderSyncClient::Error syncEngine::push(const KOReaderProgress& progress) {
  return KOReaderSyncClient::updateProgress(progress);
}
