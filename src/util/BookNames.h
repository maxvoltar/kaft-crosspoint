#pragma once

#include <string>
#include <vector>

struct BookName {
  std::string title;
  std::string author;  // empty when the Library does not know it
};

// The titles and authors the Library shows for the books at `paths`, in the same order. A book the
// Library index does not hold goes by its file name, and so do all without `useIndex`: without PSRAM
// each lookup reads through the index on the card.
std::vector<BookName> lookUpBookNames(const std::vector<std::string>& paths, bool useIndex = true);
