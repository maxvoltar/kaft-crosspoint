#pragma once

#include <cstdint>

constexpr uint8_t migrateParagraphIndentSpaces(const bool hasSavedWidth, const int savedWidth,
                                               const bool extraParagraphSpacing) {
  // On is one width, 5 spaces; older saves held 1 to 5.
  if (!hasSavedWidth) return extraParagraphSpacing ? 0 : 5;
  return savedWidth > 0 ? 5 : 0;
}
