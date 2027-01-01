#include "NextBookPairing.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <KOReaderCredentialStore.h>
#include <Logging.h>
#include <Memory.h>
#include <SecureHttpClient.h>
#include <SyncServerTrust.h>

#include <algorithm>

namespace {
constexpr uint32_t REQUEST_TIMEOUT_MS = 10000;
constexpr size_t MAX_ANSWER = 4096;
}  // namespace

NextBookPairing::NextBookPairing() = default;
NextBookPairing::~NextBookPairing() = default;

int NextBookPairing::post(const char* path, const JsonDocument& request, JsonDocument& answer) {
  answer.clear();
  if (!http) {
    http = makeUniqueNoThrow<freeink::SecureHttpClient>();
    if (!http) return 0;
    syncServerTrust::apply(*http);
    http->setTimeout(REQUEST_TIMEOUT_MS);
  }
  if (!http->begin(KOREADER_STORE.getBaseUrl() + path)) return 0;
  http->addHeader("Content-Type", "application/json");
  std::string body;
  serializeJson(request, body);
  std::string text;
  const int status = http->sendRequest("POST", reinterpret_cast<const uint8_t*>(body.data()), body.size(),
                                       [&text](const uint8_t* data, const size_t length) {
                                         if (text.size() + length > MAX_ANSWER) return false;
                                         text.append(reinterpret_cast<const char*>(data), length);
                                         return true;
                                       });
  if (status <= 0 || !http->responseComplete()) return 0;
  // A refusal says why in its body, so every status is read.
  if (deserializeJson(answer, text) != DeserializationError::Ok) answer.clear();
  return status;
}

NextBookPairing::Result NextBookPairing::start() {
  KOREADER_STORE.setServer(KOReaderServer::NEXTBOOK);
  deviceCode.clear();
  refusal.clear();
  JsonDocument request;
  request["client"] = "Kaft";
  request["client_version"] = CROSSPOINT_VERSION " CrossPoint";
  request["device"] = BoardConfig::ACTIVE.name;
  JsonDocument answer;
  const int status = post("/api/v1/pair", request, answer);
  if (status == 200) {
    deviceCode = answer["device_code"] | "";
    userCode = answer["user_code"] | "";
    pairLink = answer["verification_uri_complete"] | "";
  }
  if (deviceCode.empty() || userCode.empty() || pairLink.empty()) {
    LOG_ERR("PAIR", "No code (HTTP %d)", status);
    deviceCode.clear();
    return Result::Unreachable;
  }
  intervalMs = std::clamp(answer["interval"] | 5U, 1U, 60U) * 1000U;
  lifetimeMs = std::clamp(answer["expires_in"] | 600U, 60U, 3600U) * 1000U;
  startedMs = lastAskedMs = millis();
  return Result::Waiting;
}

bool NextBookPairing::pollDue() const { return !deviceCode.empty() && millis() - lastAskedMs >= intervalMs; }

NextBookPairing::Result NextBookPairing::poll() {
  // Checked here as well, so that it also ends without Wi-Fi.
  if (millis() - startedMs >= lifetimeMs) return Result::Expired;
  JsonDocument request;
  request["device_code"] = deviceCode;
  const Result result = ask(request);
  return result == Result::Unreachable ? Result::Waiting : result;
}

NextBookPairing::Result NextBookPairing::confirm(const std::string& number) {
  JsonDocument request;
  request["device_code"] = deviceCode;
  request["confirmation_code"] = number;
  return ask(request);
}

NextBookPairing::Result NextBookPairing::ask(const JsonDocument& request) {
  JsonDocument answer;
  const int status = post("/api/v1/pair/token", request, answer);
  lastAskedMs = millis();
  if (status == 200) return signIn(answer) ? Result::Connected : Result::Unreachable;
  const std::string error = answer["error"] | "";
  LOG_DBG("PAIR", "HTTP %d %s", status, error.c_str());
  if (status != 400) return Result::Unreachable;  // no answer, too many requests, or a fault on their side
  if (error == "authorization_pending") return Result::Waiting;
  if (error == "slow_down") {
    intervalMs += 5000;
    return Result::Waiting;
  }
  if (error == "confirmation_required") return Result::NeedsNumber;
  if (error == "invalid_confirmation_code") return Result::WrongNumber;
  if (error == "access_denied") {
    refusal = answer["error_description"] | "";
    return Result::Refused;
  }
  // invalid_grant: a code that is unknown or used up. Only a new one helps.
  if (error == "expired_token" || error == "invalid_grant") return Result::Expired;
  LOG_ERR("PAIR", "Refused: %s", error.c_str());
  return Result::Unreachable;
}

bool NextBookPairing::signIn(const JsonDocument& answer) {
  const std::string username = answer["username"] | "";
  const std::string password = answer["password"] | "";
  if (username.empty() || password.empty()) return false;
  KOREADER_STORE.setCredentials(username, password);
  KOREADER_STORE.setAccount(answer["account"] | "");
  KOREADER_STORE.setSignedIn();
  // NextBook finds a book by its title, author and ISBN.
  KOREADER_STORE.setSendMetadata(true);
  KOREADER_STORE.saveToFile();
  deviceCode.clear();
  return true;
}
