#include <KOReaderCredentialStore.h>

#include <cassert>
#include <cstdio>

namespace {
// Loads a config and returns it as it would be saved.
JsonDocument load(const char* json) {
  JsonDocument in;
  assert(!deserializeJson(in, json));
  KOREADER_STORE.resaveRequested = false;
  assert(KOREADER_STORE.fromJson(in.as<JsonVariantConst>()));
  JsonDocument out;
  KOREADER_STORE.toJson(out);
  return out;
}
}  // namespace

int main() {
  // No config yet: books are matched by content, as in KOReader.
  assert(KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::BINARY);

  // A config from Kaft 1.2.0 or CrossPoint moves to Binary once; the rest stays.
  JsonDocument saved =
      load(R"({"cfgVersion":3,"username":"reader","password_obf":"pw","serverUrl":"https://my.server","serverType":1,)"
           R"("matchMethod":0,"syncBehavior":1})");
  assert(KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::BINARY && KOREADER_STORE.resaveRequested);
  assert(KOREADER_STORE.getUsername() == "reader" && KOREADER_STORE.getServerUrl() == "https://my.server");
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::KOSYNC);

  // It is not saved again on the next start.
  std::string json;
  serializeJson(saved, json);
  load(json.c_str());
  assert(KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::BINARY && !KOREADER_STORE.resaveRequested);

  // Filename chosen after that is kept.
  KOREADER_STORE.setMatchMethod(DocumentMatchMethod::FILENAME);
  JsonDocument chosen;
  KOREADER_STORE.toJson(chosen);
  json.clear();
  serializeJson(chosen, json);
  load(json.c_str());
  assert(KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::FILENAME && !KOREADER_STORE.resaveRequested);

  // A config from before the signed-in key was syncing, so it stays signed in.
  assert(KOREADER_STORE.isSignedIn());
  // A new password has to be accepted by the server first; the same one changes nothing.
  KOREADER_STORE.setCredentials("reader", KOREADER_STORE.getPassword());
  assert(KOREADER_STORE.isSignedIn());
  KOREADER_STORE.setCredentials("reader", "other");
  assert(!KOREADER_STORE.isSignedIn() && KOREADER_STORE.hasCredentials());
  JsonDocument signedOut;
  KOREADER_STORE.toJson(signedOut);
  json.clear();
  serializeJson(signedOut, json);
  load(json.c_str());
  assert(!KOREADER_STORE.isSignedIn());
  KOREADER_STORE.setSignedIn();
  assert(KOREADER_STORE.isSignedIn());

  // The server by name, and the type that goes with it. Another server needs another sign-in.
  assert(KOREADER_STORE.getServer() == KOReaderServer::CUSTOM);
  KOREADER_STORE.setSyncClippings(true);
  KOREADER_STORE.setServer(KOReaderServer::CROSSPOINT);
  assert(KOREADER_STORE.getServer() == KOReaderServer::CROSSPOINT && KOREADER_STORE.getServerUrl().empty());
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::CROSSPOINT && !KOREADER_STORE.isSignedIn());
  assert(KOREADER_STORE.getSyncClippings());
  KOREADER_STORE.setServer(KOReaderServer::KOREADER);
  assert(KOREADER_STORE.getServer() == KOReaderServer::KOREADER);
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::KOSYNC && !KOREADER_STORE.offersClippings());
  // The choice itself survives a visit to that server.
  assert(KOREADER_STORE.getSyncClippings());
  KOREADER_STORE.setServerUrl("https://sync.koreader.rocks/");
  assert(KOREADER_STORE.getServer() == KOReaderServer::KOREADER);
  KOREADER_STORE.setServerUrl("my.server:8080");
  assert(KOREADER_STORE.getServer() == KOReaderServer::CUSTOM);
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::KOSYNC);

  // NextBook: the ISBN and book changes, no clippings, no plain password; a paired reader shows its owner.
  KOREADER_STORE.setServer(KOReaderServer::NEXTBOOK);
  assert(KOREADER_STORE.getBaseUrl() == "https://sync.getnextbook.com");
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::OTHER && KOREADER_STORE.supportsExtendedMetadata());
  assert(!KOREADER_STORE.offersClippings() && KOREADER_STORE.offersOnlyBookChanges());
  assert(!KOREADER_STORE.sendsBasicAuthorization());
  KOREADER_STORE.setCredentials("k7m2qx9p", "secret");
  KOREADER_STORE.setAccount("@reader");
  KOREADER_STORE.setSignedIn();
  JsonDocument paired;
  KOREADER_STORE.toJson(paired);
  json.clear();
  serializeJson(paired, json);
  load(json.c_str());
  assert(KOREADER_STORE.isSignedIn() && KOREADER_STORE.getAccountName() == "@reader");
  KOREADER_STORE.signOut();
  assert(KOREADER_STORE.getUsername().empty() && KOREADER_STORE.getAccountName().empty());

  // Its first address, typed as Custom before it was in the list: still signed in.
  load(
      R"({"cfgVersion":3,"username":"k7m2qx9p","password_obf":"pw","serverUrl":"https://sync.nextbook.ai/","serverType":1,"signedIn":true})");
  assert(KOREADER_STORE.getServer() == KOReaderServer::NEXTBOOK && KOREADER_STORE.isSignedIn());
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::OTHER && KOREADER_STORE.resaveRequested);

  // A type chosen by hand in an older version stays with its address.
  load(
      R"({"cfgVersion":3,"username":"reader","password_obf":"pw","serverUrl":"https://my.crosspoint","serverType":2})");
  assert(KOREADER_STORE.getServerType() == KOReaderServerType::OTHER && KOREADER_STORE.isSignedIn());

  // Custom headers of an older version leave the file at once.
  JsonDocument withoutHeaders = load(
      R"({"cfgVersion":3,"username":"reader","password_obf":"pw","serverType":0,"kaftBinaryDefault":true,"headers":[{"name":"X"}]})");
  assert(KOREADER_STORE.resaveRequested && withoutHeaders["headers"].isNull());

  // Signing out keeps only the username.
  KOREADER_STORE.signOut();
  assert(!KOREADER_STORE.isSignedIn() && KOREADER_STORE.getPassword().empty());
  assert(KOREADER_STORE.getUsername() == "reader");
  puts("Credential store tests passed");
}
