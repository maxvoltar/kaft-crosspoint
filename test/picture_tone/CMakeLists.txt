add_executable(PictureToneTest PictureToneTest.cpp ${REPO_ROOT}/lib/GfxRenderer/PictureTone.cpp)
target_link_libraries(PictureToneTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PictureToneTest)
