#pragma once

#include <SdCardFontRegistry.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "BoardFontSizes.h"
#include "fontIds.h"

// The built-in Noto Sans family is compiled in at exactly these
// point sizes (see the global font objects in main.cpp).
inline constexpr uint8_t BUILTIN_READER_POINT_SIZES[] = {12, 14, 16, 18};

// Selects a built-in size without loading it; returns 0 for other font families.
inline int builtinReaderFontVariant(const int fontId, const float scale) {
  static constexpr int FAMILIES[][std::size(BUILTIN_READER_POINT_SIZES)] = {
      {NOTOSANS_12_FONT_ID, NOTOSANS_14_FONT_ID, NOTOSANS_16_FONT_ID, NOTOSANS_18_FONT_ID},
  };
  for (const int* family : FAMILIES) {
    const int* end = family + std::size(BUILTIN_READER_POINT_SIZES);
    const int* base = std::find(family, end, fontId);
    if (base == end) continue;
    const float target = BUILTIN_READER_POINT_SIZES[base - family] * scale;
    size_t pick = scale < 1.0f ? 0 : static_cast<size_t>(base - family);
    for (size_t i = 0; i < std::size(BUILTIN_READER_POINT_SIZES); ++i) {
      const float points = BUILTIN_READER_POINT_SIZES[i];
      // Shrinking rounds down; growing takes the nearest available size.
      if (scale < 1.0f ? points <= target
                       : std::fabs(points - target) < std::fabs(BUILTIN_READER_POINT_SIZES[pick] - target)) {
        pick = i;
      }
    }
    return family[pick];
  }
  return 0;
}

// Closest entry in `sizes` (ascending, `count` > 0) to `pt`; ties resolve to the
// smaller size. Takes a raw range rather than a vector because getReaderFontId()
// runs inside the page render loop and must not allocate.
uint8_t snapToNearestPointSize(const uint8_t* sizes, size_t count, uint8_t pt);

// The built-in reading font's size nearest to `pt`. The bundled Allo is TrueType, so it takes every
// size a font on the card does.
inline uint8_t builtinReaderSize(const uint8_t pt) {
#if CROSSPOINT_ALLO_ONLY_UI
  return std::clamp(pt, MIN_VECTOR_READER_POINT_SIZE, MAX_VECTOR_READER_POINT_SIZE);
#else
  return snapToNearestPointSize(BUILTIN_READER_POINT_SIZES, std::size(BUILTIN_READER_POINT_SIZES), pt);
#endif
}

// SETTINGS.fontSizeEighths kept within what a TrueType reader font can be set to.
inline uint16_t vectorReaderSizeEighths(const uint16_t size) {
  return std::clamp<uint16_t>(size, MIN_VECTOR_READER_POINT_SIZE * 8, MAX_VECTOR_READER_POINT_SIZE * 8);
}

// Font size in real points (1/72 inch on the glass) for the Kaft size sheet.
// Off (sizes and labels stay CrossPoint's) for other themes and for boards
// without a known pixel density.
bool readerSizesInRealPoints();
// A reader size's label. In real points when readerSizesInRealPoints(): halves
// up to 16, whole points above, where a whole step is small enough. Else the
// size itself.
std::string readerSizeLabel(uint16_t sizeEighths);
// The sizes the size sheet steps through, ascending, in eighths of a point
// (SETTINGS.fontSizeEighths). A TrueType font on Kaft gets one per label; a
// .cpfont family the sizes it ships. Never empty.
std::vector<uint16_t> readerSizeSteps(const SdCardFontRegistry* registry, const char* sdFamilyName);
// Index in `steps` for the stored size: the step with the same label, else the
// nearest one.
int readerSizeStepIndex(const std::vector<uint16_t>& steps, uint16_t sizeEighths);
