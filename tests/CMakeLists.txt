find_package(GTest CONFIG REQUIRED)

add_executable(elle-tests)

target_link_libraries(elle-tests PRIVATE
  GTest::gtest_main
  core
)

target_include_directories(elle-tests PRIVATE ${CMAKE_SOURCE_DIR}/src)

# Tests
add_subdirectory(core)

include(GoogleTest)
gtest_discover_tests(elle-tests PROPERTIES TIMEOUT 30)
