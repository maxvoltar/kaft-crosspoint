add_executable(BookChapterTitleTest BookChapterTitleTest.cpp)

target_include_directories(BookChapterTitleTest PRIVATE ../../src)

target_link_libraries(BookChapterTitleTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookChapterTitleTest)
