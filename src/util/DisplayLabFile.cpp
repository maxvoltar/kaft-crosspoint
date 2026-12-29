#include "DisplayLabFile.h"

#if CROSSPOINT_DISPLAY_LAB
#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

namespace displaylab {

bool saveToCard() {
  struct Log {
    Draw draws[LOG_SIZE];
  };
  auto log = makeUniqueNoThrow<Log>();  // 640 bytes: too much for a task's stack
  if (!log) return false;
  JsonDocument doc;
  doc["version"] = CROSSPOINT_VERSION;
  const char* const controller = display.controllerName();
  doc["display"] = controller ? controller : "unknown";
  const JsonObject knobs = doc["settings"].to<JsonObject>();
  for (int i = 0; i < KNOB_COUNT; ++i) {
    const auto knob = static_cast<Knob>(i);
    if (available(knob)) knobs[info(knob).key] = value(knob);
  }
  const JsonArray draws = doc["log"].to<JsonArray>();  // newest first
  const size_t count = copyLog(log->draws);
  for (size_t i = 0; i < count; ++i) {
    const Draw& draw = log->draws[i];
    const JsonObject entry = draws.add<JsonObject>();
    entry["at_ms"] = draw.atMs;
    entry["draw"] = draw.kind;
    entry["ms"] = draw.ms;
    if (draw.amount >= 0) entry[CROSSPOINT_GRAY_UI_4TONE ? "percent" : "pixels"] = draw.amount;
  }
  String json;
  serializeJsonPretty(doc, json);
  if (doc.overflowed() || !Storage.writeFile(FILE_PATH, json)) {
    LOG_ERR("LAB", "cannot save %s", FILE_PATH);
    return false;
  }
  return true;
}

void loadFromCard() {
  if (!Storage.exists(FILE_PATH)) return;
  JsonDocument doc;
  if (deserializeJson(doc, Storage.readFile(FILE_PATH))) {
    LOG_ERR("LAB", "cannot read %s", FILE_PATH);
    return;
  }
  const JsonObjectConst knobs = doc["settings"];
  for (int i = 0; i < KNOB_COUNT; ++i) {
    const auto knob = static_cast<Knob>(i);
    const JsonVariantConst saved = knobs[info(knob).key];
    if (saved.is<int>() && !set(knob, saved.as<int>())) LOG_ERR("LAB", "%s: unknown value", info(knob).key);
  }
}

}  // namespace displaylab
#endif
