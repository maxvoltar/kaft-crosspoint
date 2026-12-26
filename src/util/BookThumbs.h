#pragma once

#include <cstdint>
#include <string>

// Cover thumbs for book lists (Library list and grid, end of book): one BMP per
// size in the book's own cache folder.
namespace bookthumbs {

// Books that get cover thumbs: EPUB and XTC.
bool hasCoverThumb(const std::string& book);

// The thumb of `book` at `pixels`, named by the book's cache folder; empty when the
// book has none.
std::string thumbPath(const std::string& book, int pixels);

// Makes the thumb of `book`. One book parser lives at a time; both exceed the stack
// budget. NoMemory is worth another try later; Failed is not.
enum class Result : uint8_t { Made, Failed, NoMemory };
Result make(const std::string& book, int pixels);

// make(), and for a book that fails, an empty thumb file, so it shows "no cover" and
// is not parsed again. True when a thumb (or that marker) is now on the card.
bool makeOrMark(const std::string& book, const std::string& thumb, int pixels, Result* result = nullptr);

}  // namespace bookthumbs
