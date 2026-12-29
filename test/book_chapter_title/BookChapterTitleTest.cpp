#include <gtest/gtest.h>

#include "util/BookChapterTitle.h"

using bookchapter::chapterLabel;
using bookchapter::chapterPart;

TEST(BookChapterTitle, WritesTheChaptersOwnNumberOneWay) {
  EXPECT_EQ(chapterLabel("3. The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("3.The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("3: The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("3) The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("3 - The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("12 \u2014 The Storm"), "12. The Storm");
  EXPECT_EQ(chapterLabel("Chapter 3: The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("CHAPTER 3 \u2013 The Storm"), "3. The Storm");
  EXPECT_EQ(chapterLabel("Hoofdstuk 3. De storm"), "3. De storm");
}

TEST(BookChapterTitle, LeavesOtherNamesAlone) {
  for (const char* name : {"The Storm", "Chapter 3", "Chapter", "Chapter ", "3", "3.", "20 Years Later", "3-D Printing",
                           "3.1 Storm", "10:04", "3... 2... 1...", "1984: A Novel", "III. The Storm",
                           "Part 2: The Return", "Chapter One: Storm", "Chapters 3: Storm", "3 -", ""}) {
    EXPECT_EQ(chapterLabel(name), bookchapter::trim(name)) << name;
  }
  EXPECT_EQ(chapterLabel("  The Storm\n"), "The Storm");
}

TEST(BookChapterTitle, LeavesOutAChapterThatRepeatsTheBook) {
  EXPECT_EQ(chapterPart("Dune", "Dune "), "");
  EXPECT_EQ(chapterPart("Dune", ""), "");
  EXPECT_EQ(chapterPart("", "3: Storm"), "3. Storm");
}

TEST(BookChapterTitle, GivesTheBookWhatTheChapterLeaves) {
  EXPECT_EQ(bookchapter::bookRoom(100, 30), 70);
  EXPECT_EQ(bookchapter::bookRoom(100, 90), 50);
}
