#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <cstdint>
#include <string>

// Document matching method for KOReader sync
enum class DocumentMatchMethod : uint8_t {
  FILENAME = 0,  // Match by filename (simpler, works across different file sources)
  BINARY = 1,    // Match by partial MD5 of file content (more accurate, but files must be identical)
};

// The servers Kaft offers by name; any other address is Custom.
enum class KOReaderServer : uint8_t { KOREADER, CROSSPOINT, NEXTBOOK, CUSTOM };

// Protocol family/capability profile selected for the configured sync server.
enum class KOReaderServerType : uint8_t {
  CROSSPOINT = 0,  // CrossPoint protocol extensions, including rich position.
  KOSYNC = 1,      // Strict standard KOSync payloads.
  OTHER = 2,       // Compatible custom servers that accept CrossPoint-style extensions.
};

/**
 * Singleton class for storing KOReader sync credentials on the SD card.
 * Passwords are XOR-obfuscated with the device's unique hardware MAC address
 * and base64-encoded before writing to JSON (not cryptographically secure,
 * but prevents casual reading and ties credentials to the specific device).
 */

class KOReaderCredentialStore : public PersistableStore<KOReaderCredentialStore> {
 private:
  std::string username;
  std::string password;
  std::string account;    // Who a paired reader belongs to, such as "@reader"; its username is a random one
  std::string serverUrl;  // Custom sync server URL (empty = default)
  DocumentMatchMethod matchMethod = DocumentMatchMethod::BINARY;  // KOReader's own default
  bool sendMetadata = true;                                       // Send document metadata with progress sync
  bool syncClippings = false;                                     // Opt-in crosspoint-sync extension
  bool syncOnSleep = false;                                       // Sync the open book when the device sleeps
  KOReaderServerType serverType = KOReaderServerType::CROSSPOINT;
  bool signedIn = false;  // The server accepted this username and password

  // Private constructor for singleton
  KOReaderCredentialStore() = default;
  ~KOReaderCredentialStore() = default;

  friend class PersistableStore<KOReaderCredentialStore>;

 public:
  static const char* getFilePath() { return "/.crosspoint/koreader.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  // Credential management. A changed username or password has to be signed in again.
  void setCredentials(const std::string& user, const std::string& pass);
  const std::string& getUsername() const { return username; }
  const std::string& getPassword() const { return password; }

  // The name to show for the signed-in account.
  const std::string& getAccountName() const { return account.empty() ? username : account; }
  bool hasAccount() const { return !account.empty(); }
  void setAccount(const std::string& name) { account = name; }

  // Get MD5 hash of password for API authentication
  std::string getMd5Password() const;

  // HTTP Basic Authorization header value for servers that check Basic auth
  std::string getBasicAuthorization() const;
  // It carries the plain password, so a server known to ignore it does not get it.
  bool sendsBasicAuthorization() const { return getServer() != KOReaderServer::NEXTBOOK; }

  // Check if credentials are set
  bool hasCredentials() const;

  // Signed in: what syncing needs. Set once the server accepted the credentials.
  bool isSignedIn() const { return signedIn && hasCredentials(); }
  void setSignedIn() { signedIn = true; }
  // Forgets the password; a username that was typed stays for the next sign-in.
  void signOut();

  // Server URL management. A changed address chooses the server type and has to be signed in again.
  void setServerUrl(const std::string& url);
  const std::string& getServerUrl() const { return serverUrl; }

  // Get base URL for API calls (with http:// normalization if no protocol, falls back to default)
  std::string getBaseUrl() const;

  // The server by name. setServer() is for the named ones; Custom takes setServerUrl().
  KOReaderServer getServer() const;
  void setServer(KOReaderServer server);

  // Server protocol/capability profile.
  void setServerType(KOReaderServerType type);
  KOReaderServerType getServerType() const { return serverType; }
  bool supportsRichProgress() const { return serverType != KOReaderServerType::KOSYNC; }
  bool supportsExtendedMetadata() const { return serverType == KOReaderServerType::OTHER; }

  // Document matching method
  void setMatchMethod(DocumentMatchMethod method);
  DocumentMatchMethod getMatchMethod() const { return matchMethod; }

  // Send metadata setting
  void setSendMetadata(bool enabled);
  bool getSendMetadata() const { return sendMetadata; }

  void setSyncClippings(bool enabled) { syncClippings = enabled; }
  bool getSyncClippings() const { return syncClippings; }
  // These two have no place for clippings, and asking for one would fail the whole sync.
  bool offersClippings() const {
    const KOReaderServer server = getServer();
    return server != KOReaderServer::KOREADER && server != KOReaderServer::NEXTBOOK;
  }
  // Takes finished marks and ratings but no bookmarks or reading sessions, so there is nothing to ask it first.
  bool offersOnlyBookChanges() const { return getServer() == KOReaderServer::NEXTBOOK; }

  void setSyncOnSleep(bool enabled) { syncOnSleep = enabled; }
  bool getSyncOnSleep() const { return syncOnSleep; }
};

// Helper macro to access credential store
#define KOREADER_STORE KOReaderCredentialStore::getInstance()
