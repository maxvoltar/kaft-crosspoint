#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <memory>
#include <string>

namespace freeink {
class SecureHttpClient;
}

// Signs the reader in to NextBook without typing a username and password: the OAuth device authorization
// grant (RFC 8628), plus a number that the phone shows and the person types here. The device code is a
// secret: it stays in this object and is never logged.
class NextBookPairing {
 public:
  enum class Result : uint8_t {
    Waiting,      // not approved yet
    NeedsNumber,  // approved; the phone shows the number
    WrongNumber,
    Connected,  // signed in, and saved
    Refused,    // declined, too many wrong numbers, or too many readers: see reason()
    Expired,
    Unreachable,
  };

  NextBookPairing();
  ~NextBookPairing();

  // Asks for a code. Waiting when there is one.
  Result start();
  // True when it is time to ask whether the phone has approved.
  bool pollDue() const;
  Result poll();
  Result confirm(const std::string& number);

  const std::string& code() const { return userCode; }  // such as WDJB-MJHT
  const std::string& link() const { return pairLink; }  // what the QR code holds
  const std::string& reason() const { return refusal; }

 private:
  // Returns the HTTP status; 0 or less without an answer.
  int post(const char* path, const JsonDocument& request, JsonDocument& answer);
  Result ask(const JsonDocument& request);
  bool signIn(const JsonDocument& answer);

  std::unique_ptr<freeink::SecureHttpClient> http;  // kept open: a new secure connection for each poll is slow
  std::string deviceCode;
  std::string userCode;
  std::string pairLink;
  std::string refusal;
  uint32_t intervalMs = 0;
  uint32_t lastAskedMs = 0;
  uint32_t startedMs = 0;
  uint32_t lifetimeMs = 0;
};
