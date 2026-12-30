add_executable(SideSwipeTest SideSwipeTest.cpp)

target_include_directories(SideSwipeTest PRIVATE
  ../../src
  ${REPO_ROOT}/freeink-sdk/libs/ui/FreeInkUI/include
)

target_link_libraries(SideSwipeTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(SideSwipeTest)
