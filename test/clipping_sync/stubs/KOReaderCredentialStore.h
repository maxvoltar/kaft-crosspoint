#pragma once
#include <string>

enum class KOReaderServerType { CROSSPOINT, KOSYNC, OTHER };
enum class DocumentMatchMethod { FILENAME, BINARY };

struct SyncCredentials {
  bool enabled = true;
  KOReaderServerType serverType = KOReaderServerType::CROSSPOINT;
  KOReaderServerType getServerType() const { return serverType; }
  DocumentMatchMethod matchMethod = DocumentMatchMethod::BINARY;
  DocumentMatchMethod getMatchMethod() const { return matchMethod; }
  bool getSyncClippings() const { return enabled; }
  bool offersClippings() const { return true; }
  bool isSignedIn() const { return true; }
  std::string username = "reader";
  std::string getUsername() const { return username; }
  std::string getMd5Password() const { return "key"; }
  std::string getBasicAuthorization() const { return "Basic cmVhZGVyOnBhc3M="; }
  std::string getBaseUrl() const { return "https://sync.test"; }
};
inline SyncCredentials syncCredentials;
#define KOREADER_STORE syncCredentials
