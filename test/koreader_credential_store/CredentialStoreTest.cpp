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
  puts("Credential store tests passed");
}
