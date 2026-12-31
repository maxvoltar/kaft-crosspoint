#pragma once

#include <StreamingJsonParser.h>

#include <cstddef>
#include <cstdint>

class ReleaseJsonParser {
 public:
  ReleaseJsonParser();

  ReleaseJsonParser(const ReleaseJsonParser&) = delete;
  ReleaseJsonParser& operator=(const ReleaseJsonParser&) = delete;

  void reset();
  void feed(const char* data, size_t len);

  // Release-asset filename to match (default "firmware.bin").
  void setFirmwareAssetName(const char* name);

  bool foundTag() const;
  bool foundFirmware() const;
  const char* getTagName() const;
  const char* getFirmwareUrl() const;
  size_t getFirmwareSize() const;
  // "2026-12-31T18:05:00Z", or "" when the release has none.
  const char* getPublishedAt() const;
  // The list under the heading "What's new" of the release text, one item per line; "" without one. Only the
  // first StreamingJsonParser::TOKEN_BUF_SIZE bytes of the text are read, so the list goes at its top. Items past
  // the 16th, or that no longer fit whatsNew, are left out.
  const char* getWhatsNew() const;

 private:
  enum class Position : uint8_t {
    TOP_LEVEL,
    IN_ASSETS_ARRAY,
    IN_ASSET_OBJECT,
  };

  enum class LastKey : uint8_t {
    NONE,
    TAG_NAME,
    ASSETS,
    ASSET_NAME,
    ASSET_URL,
    ASSET_SIZE,
    PUBLISHED_AT,
    BODY,
  };

  static void sOnKey(void* ctx, const char* key, size_t len);
  static void sOnString(void* ctx, const char* value, size_t len);
  static void sOnStringPrefix(void* ctx, const char* value, size_t len);
  static void sOnNumber(void* ctx, const char* value, size_t len);
  static void sOnBool(void* ctx, bool value);
  static void sOnNull(void* ctx);
  static void sOnObjectStart(void* ctx);
  static void sOnObjectEnd(void* ctx);
  static void sOnArrayStart(void* ctx);
  static void sOnArrayEnd(void* ctx);

  void commitAsset();
  void readWhatsNew(const char* body, size_t len, bool cutOff);

  StreamingJsonParser parser;

  Position position;
  LastKey lastKey;
  uint8_t depth;
  uint8_t assetDepth;

  char tagName[32];
  char firmwareUrl[512];
  size_t firmwareSize;
  bool tagFound;
  bool firmwareFound;

  char currentAssetName[48];
  char currentAssetUrl[512];
  size_t currentAssetSize;

  char firmwareAssetName[48];

  char publishedAt[24];
  char whatsNew[768];
};
