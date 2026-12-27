add_executable(BookOrbitSmartSyncTest
  BookOrbitSmartSyncTest.cpp
  BookOrbitMarkerFileTest.cpp
  ${REPO_ROOT}/src/activities/reader/bookorbit/BookOrbitSyncMarkerFile.cpp
)

target_include_directories(BookOrbitSmartSyncTest PRIVATE
  ${REPO_ROOT}/src/util
  ${REPO_ROOT}/src
  ${REPO_ROOT}/test/bookorbit_download_index/stubs
)

target_link_libraries(BookOrbitSmartSyncTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitSmartSyncTest)
