cmake_minimum_required(VERSION 3.20)

find_package(GTest CONFIG REQUIRED)

# option(TEST_CORE "Test core library" ON)
# option(TEST_RENDER "Test render library" ON)

# Tests
# if(TEST_CORE)
# add_subdirectory(core)
# endif()
# if(TEST_RENDER)
# add_subdirectory(render)
# endif()

# Test executable
add_executable(elle-tests
  test_main.cpp
)

target_link_libraries(elle-tests PRIVATE
  GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(elle-tests)
