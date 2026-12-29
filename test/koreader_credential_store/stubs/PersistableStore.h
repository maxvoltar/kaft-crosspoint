#pragma once
#include <ArduinoJson.h>

#include <string>

// The store's JSON without the SD card.
template <typename T>
class PersistableStore {
 public:
  static T& getInstance() {
    static T instance;
    return instance;
  }
  bool resaveRequested = false;

 protected:
  void requestResave() { resaveRequested = true; }
  static std::string extractPassword(JsonVariantConst doc, bool&) { return doc["password_obf"] | ""; }
};
