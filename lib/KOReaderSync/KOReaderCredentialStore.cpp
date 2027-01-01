#include "KOReaderCredentialStore.h"

#include <Logging.h>
#include <MD5Builder.h>
#include <ObfuscationUtils.h>
#include <base64.h>

namespace {
// Default sync server URL. crosspoint-sync speaks the full KOSync protocol, so
// pointing at any other kosync server (e.g. https://sync.koreader.rocks:443)
// still works via the custom server URL setting.
constexpr char DEFAULT_SERVER_URL[] = "https://sync.crosspointreader.com";

// KOReader's own server, and the default before config version 2. Configs saved without a
// version stamp and an empty serverUrl were implicitly syncing here — they get pinned on upgrade.
constexpr char KOREADER_SERVER_URL[] = "https://sync.koreader.rocks:443";
constexpr char KOREADER_SERVER_URL_NO_PORT[] = "https://sync.koreader.rocks";

constexpr char NEXTBOOK_SERVER_URL[] = "https://sync.getnextbook.com";
constexpr char NEXTBOOK_SERVER_URL_OLD[] = "https://sync.nextbook.ai";  // its first address, which keeps working

// Bumped when a change to defaults would alter behavior for existing configs.
constexpr uint8_t CONFIG_VERSION = 3;

// Kaft's own marker, apart from CONFIG_VERSION, which belongs to CrossPoint: present once
// the config has moved to matching books by content.
constexpr char BINARY_DEFAULT_KEY[] = "kaftBinaryDefault";
}  // namespace

void KOReaderCredentialStore::toJson(JsonDocument& doc) const {
  doc["cfgVersion"] = CONFIG_VERSION;
  doc["username"] = getUsername();
  doc["password_obf"] = obfuscation::obfuscateToBase64(getPassword());
  doc["serverUrl"] = getServerUrl();
  doc["serverType"] = static_cast<uint8_t>(getServerType());
  doc["matchMethod"] = static_cast<uint8_t>(getMatchMethod());
  doc[BINARY_DEFAULT_KEY] = true;
  doc["sendMetadata"] = getSendMetadata();
  doc["syncClippings"] = getSyncClippings();
  doc["syncOnSleep"] = getSyncOnSleep();
  doc["signedIn"] = signedIn;
  if (!account.empty()) doc["account"] = account;
}

bool KOReaderCredentialStore::fromJson(JsonVariantConst doc) {
  std::string user = doc["username"] | "";

  bool needsResave = false;
  std::string pass = extractPassword(doc, needsResave);

  setCredentials(user, pass);
  setServerUrl(doc["serverUrl"] | "");

  // The default server changed in config v2 (sync.koreader.rocks -> crosspoint-sync).
  // A pre-v2 config with credentials and no explicit URL was actively syncing
  // against the old default — pin that URL so the upgrade doesn't switch servers
  // out from under the user. Fresh setups get the new default.
  const uint8_t cfgVersion = doc["cfgVersion"] | (uint8_t)1;
  if (cfgVersion < 2) {
    if (getServerUrl().empty() && hasCredentials()) {
      LOG_DBG("KRS", "Pre-v2 config used the old default server; pinning %s", KOREADER_SERVER_URL);
      setServerUrl(KOREADER_SERVER_URL);
    }
    needsResave = true;
  }

  // v3 replaces hostname-based enhanced-progress detection with an explicit
  // protocol profile. Preserve previous behavior on upgrade: only the built-in
  // CrossPoint URL was enhanced, while every custom URL was strict KOSync.
  const JsonVariantConst serverTypeValue = doc["serverType"];
  if (cfgVersion < CONFIG_VERSION || serverTypeValue.isNull()) {
    setServerType(getBaseUrl() == DEFAULT_SERVER_URL ? KOReaderServerType::CROSSPOINT : KOReaderServerType::KOSYNC);
    needsResave = true;
  } else {
    const uint8_t type = serverTypeValue.as<uint8_t>();
    if (type <= static_cast<uint8_t>(KOReaderServerType::OTHER)) {
      setServerType(static_cast<KOReaderServerType>(type));
    } else {
      LOG_DBG("KRS", "Invalid serverType %u in JSON, resetting to KOSYNC", type);
      setServerType(KOReaderServerType::KOSYNC);
      needsResave = true;
    }
  }

  // Typed as a Custom address before NextBook was in the list.
  if (getServer() == KOReaderServer::NEXTBOOK && serverType != KOReaderServerType::OTHER) {
    setServerType(KOReaderServerType::OTHER);
    needsResave = true;
  }

  // Older configs stored Filename whether or not anyone chose it, so all of them move to
  // Binary once. A later choice of Filename is kept. Progress stored under the file name
  // is still found (syncEngine::pull).
  uint8_t method = doc["matchMethod"] | static_cast<uint8_t>(DocumentMatchMethod::BINARY);
  if (!(doc[BINARY_DEFAULT_KEY] | false)) {
    method = static_cast<uint8_t>(DocumentMatchMethod::BINARY);
    needsResave = true;
  }
  if (method <= static_cast<uint8_t>(DocumentMatchMethod::BINARY)) {
    setMatchMethod(static_cast<DocumentMatchMethod>(method));
  } else {
    LOG_DBG("KRS", "Invalid matchMethod %u in JSON, resetting to BINARY", method);
    setMatchMethod(DocumentMatchMethod::BINARY);
  }
  setSendMetadata(doc["sendMetadata"] | false);
  setSyncClippings(doc["syncClippings"] | false);
  setSyncOnSleep(doc["syncOnSleep"] | false);

  // Before this key, a username and password were enough to sync.
  signedIn = doc["signedIn"] | hasCredentials();
  account = doc["account"] | "";

  // Custom headers are gone; their values can be secrets, so they leave the file now.
  if (!doc["headers"].isNull()) needsResave = true;

  if (needsResave) {
    LOG_DBG("KRS", "Resaving KOReader credentials to update format");
    requestResave();
  }

  return true;
}

void KOReaderCredentialStore::setCredentials(const std::string& user, const std::string& pass) {
  if (user != username || pass != password) {
    signedIn = false;
    account.clear();
  }
  username = user;
  password = pass;
  LOG_DBG("KRS", "Set credentials for user: %s", user.c_str());
}

std::string KOReaderCredentialStore::getMd5Password() const {
  if (password.empty()) {
    return "";
  }

  // Calculate MD5 hash of password using ESP32's MD5Builder
  MD5Builder md5;
  md5.begin();
  md5.add(password.c_str());
  md5.calculate();

  return md5.toString().c_str();
}

std::string KOReaderCredentialStore::getBasicAuthorization() const {
  const std::string credentials = username + ":" + password;
  return std::string("Basic ") + base64::encode(credentials.c_str()).c_str();
}

bool KOReaderCredentialStore::hasCredentials() const { return !username.empty() && !password.empty(); }

void KOReaderCredentialStore::signOut() {
  if (getServer() == KOReaderServer::NEXTBOOK) username.clear();  // a random one, of no use to type again
  account.clear();
  password.clear();
  signedIn = false;
}

void KOReaderCredentialStore::setServerUrl(const std::string& url) {
  if (url != serverUrl) {
    serverUrl = url;
    signedIn = false;
    const KOReaderServer server = getServer();
    setServerType(server == KOReaderServer::CROSSPOINT ? KOReaderServerType::CROSSPOINT
                  : server == KOReaderServer::NEXTBOOK ? KOReaderServerType::OTHER
                                                       : KOReaderServerType::KOSYNC);
  }
  LOG_DBG("KRS", "Set server URL: %s", url.empty() ? "(default)" : url.c_str());
}

std::string KOReaderCredentialStore::getBaseUrl() const {
  std::string url;
  if (serverUrl.empty()) {
    url = DEFAULT_SERVER_URL;
  } else if (serverUrl.find("://") == std::string::npos) {
    // Normalize URL: add http:// if no protocol specified (local servers typically don't have SSL)
    url = "http://" + serverUrl;
  } else {
    url = serverUrl;
  }

  // Strip trailing slashes to avoid double-slash in API paths
  while (!url.empty() && url.back() == '/') {
    url.pop_back();
  }

  return url;
}

KOReaderServer KOReaderCredentialStore::getServer() const {
  const std::string url = getBaseUrl();
  if (url == DEFAULT_SERVER_URL) return KOReaderServer::CROSSPOINT;
  if (url == KOREADER_SERVER_URL || url == KOREADER_SERVER_URL_NO_PORT) return KOReaderServer::KOREADER;
  if (url == NEXTBOOK_SERVER_URL || url == NEXTBOOK_SERVER_URL_OLD) return KOReaderServer::NEXTBOOK;
  return KOReaderServer::CUSTOM;
}

void KOReaderCredentialStore::setServer(const KOReaderServer server) {
  if (server == KOReaderServer::CUSTOM || server == getServer()) return;
  setServerUrl(server == KOReaderServer::KOREADER   ? KOREADER_SERVER_URL
               : server == KOReaderServer::NEXTBOOK ? NEXTBOOK_SERVER_URL
                                                    : "");
}

void KOReaderCredentialStore::setServerType(KOReaderServerType type) {
  if (static_cast<uint8_t>(type) > static_cast<uint8_t>(KOReaderServerType::OTHER)) {
    type = KOReaderServerType::KOSYNC;
  }
  serverType = type;
  LOG_DBG("KRS", "Set server type: %u", static_cast<unsigned>(type));
}

void KOReaderCredentialStore::setMatchMethod(DocumentMatchMethod method) {
  matchMethod = method;
  LOG_DBG("KRS", "Set match method: %s", method == DocumentMatchMethod::FILENAME ? "Filename" : "Binary");
}

void KOReaderCredentialStore::setSendMetadata(bool enabled) {
  sendMetadata = enabled;
  LOG_DBG("KRS", "Set send metadata: %s", enabled ? "true" : "false");
}
