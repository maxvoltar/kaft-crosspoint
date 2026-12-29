#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

// The status bar title "Book + chapter": "[book] - 3. [chapter]".
namespace bookchapter {

constexpr const char* SEPARATOR = " - ";

inline std::string_view trim(std::string_view text) {
  constexpr std::string_view SPACES = " \t\r\n";
  const size_t start = text.find_first_not_of(SPACES);
  if (start == std::string_view::npos) return {};
  return text.substr(start, text.find_last_not_of(SPACES) - start + 1);
}

// Length of "Chapter" and its spaces at the start, in the languages listed; 0 without it.
inline size_t chapterWordLength(const std::string_view name) {
  constexpr std::string_view WORDS[] = {"chapter", "hoofdstuk", "kapitel", "chapitre", "capitolo", "capítulo"};
  for (const auto word : WORDS) {
    if (name.size() <= word.size() || name[word.size()] != ' ') continue;
    const bool same = std::equal(word.begin(), word.end(), name.begin(), [](const char a, const char b) {
      return a == (b >= 'A' && b <= 'Z' ? static_cast<char>(b + ('a' - 'A')) : b);
    });
    if (!same) continue;
    const size_t next = name.find_first_not_of(' ', word.size());
    return next == std::string_view::npos ? 0 : next;
  }
  return 0;
}

// The chapter's own number as "3. ": "Chapter 3: Storm", "3) Storm" and "3 - Storm" give "3. Storm".
// Any other name stays as it is. Contents entries are never counted: covers and forewords would count too.
inline std::string chapterLabel(std::string_view name) {
  name = trim(name);
  const size_t start = chapterWordLength(name);
  size_t end = start;
  while (end < name.size() && name[end] >= '0' && name[end] <= '9') ++end;
  if (end == start || end - start > 3) return std::string(name);

  std::string_view rest = name.substr(end);
  if (!rest.empty() && (rest[0] == '.' || rest[0] == ':' || rest[0] == ')')) {
    rest.remove_prefix(1);
    // "3.1 Storm", "10:04" and "3..." are not a number and a name.
    if (!rest.empty() && ((rest[0] >= '0' && rest[0] <= '9') || rest[0] == '.')) return std::string(name);
  } else {
    rest = trim(rest);
    size_t dash = 0;
    for (const std::string_view mark : {"-", "\u2013", "\u2014"}) {
      if (rest.substr(0, mark.size()) == mark) dash = mark.size();
    }
    if (dash == 0 || dash >= rest.size() || rest[dash] != ' ') return std::string(name);
    rest.remove_prefix(dash);
  }
  rest = trim(rest);
  if (rest.empty()) return std::string(name);
  return std::string(name.substr(start, end - start)).append(". ").append(rest);
}

// The chapter part of the title: empty when there is none, or when it only repeats the book's name.
inline std::string chapterPart(const std::string_view book, const std::string_view chapter) {
  return trim(book) == trim(chapter) ? std::string() : chapterLabel(chapter);
}

// The most the book's name may take of `room`: half, or more when the chapter leaves some.
constexpr int bookRoom(const int room, const int chapter) { return std::max(room / 2, room - chapter); }

}  // namespace bookchapter
