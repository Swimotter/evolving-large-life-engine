cmake_minimum_required(VERSION 3.24)
project(elle VERSION 0.1.0 LANGUAGES CXX)
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

option(BUILD_TESTS "Build tests" ON)

# Language Standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Warnings as errors
set(CMAKE_COMPILE_WARNING_AS_ERROR ON)

# Build type
# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Compiler flags
if(MSVC)
  add_compile_options(
    /W4                                         # High warning level
    /permissive-                                # Strict conformance
    $<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor> # Conforming preprocessor
    /GR-                                        # Turn off RTTI
    /EHs-c-                                     # No C++ exception handling
  )
  # Static link the MSVC runtime
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_definitions(
    _HAS_EXCEPTIONS=0
  )
else()
  # GCC / Clang (Linux and MinGW on Windows)
  add_compile_options(
    -Wall
    -Wextra                 # More warnings
    -Wpedantic              # More warnings
    -Wundef                 # Undefined warnings
    -fno-exceptions         # Disable exceptions
    -fno-rtti               # Disable RTTI
  )
  # Static link standard libraries
  if(UNIX AND NOT APPLE)
    add_link_options(-static-libgcc -static-libstdc++)
  endif()
endif()

# Engine version
add_compile_definitions(
  ENGINE_VERSION="${CMAKE_PROJECT_VERSION}"
  ENGINE_VERSION_MAJOR=${CMAKE_PROJECT_VERSION_MAJOR}
  ENGINE_VERSION_MINOR=${CMAKE_PROJECT_VERSION_MINOR}
  ENGINE_VERSION_PATCH=${CMAKE_PROJECT_VERSION_PATCH}
)

# Engine library
add_subdirectory(src)

# Tests
if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# Style
find_program(CLANG_FORMAT
  NAMES clang-format-23 clang-format
  HINTS "C:/Program Files/LLVM/bin"
)
if (CLANG_FORMAT)
  execute_process(COMMAND ${CLANG_FORMAT} --version OUTPUT_VARIABLE CLANG_FORMAT_VERSION_OUTPUT)
  string(REGEX MATCH "version ([0-9]+)" _ "${CLANG_FORMAT_VERSION_OUTPUT}")
  if(CMAKE_MATCH_1 EQUAL 23)
    file(GLOB_RECURSE FORMAT_SOURCES CONFIGURE_DEPENDS
      ${CMAKE_SOURCE_DIR}/src/*.hpp
      ${CMAKE_SOURCE_DIR}/src/*.cpp
      ${CMAKE_SOURCE_DIR}/include/*.hpp
      ${CMAKE_SOURCE_DIR}/tests/*.hpp
      ${CMAKE_SOURCE_DIR}/tests/*.cpp
    )
    add_custom_target(format
      COMMAND ${CLANG_FORMAT} -i ${FORMAT_SOURCES}
      COMMENT "Formatting sources with clang-format 23"
      VERBATIM
    )
    add_custom_target(format-check
      COMMAND ${CLANG_FORMAT} --dry-run --Werror ${FORMAT_SOURCES}
      COMMENT "Checking formatting with clang-format 23"
      VERBATIM
    )
  else()
    message(WARNING "Found ${CLANG_FORMAT} (version ${CMAKE_MATCH_1}), need clang-format 23: format targets disabled")
  endif()
else()
  message(STATUS "clang-format not found: format targets disabled")
endif()

find_program(CLANG_TIDY
  NAMES clang-tidy-23 clang-tidy
  HINTS "C:/Program Files/LLVM/bin"
)
if (CLANG_TIDY)
  execute_process(COMMAND ${CLANG_TIDY} --version OUTPUT_VARIABLE CLANG_TIDY_VERSION_OUTPUT)
  string(REGEX MATCH "version ([0-9]+)" _ "${CLANG_TIDY_VERSION_OUTPUT}")
  if(CMAKE_MATCH_1 EQUAL 23)
    file(GLOB_RECURSE TIDY_SOURCES CONFIGURE_DEPENDS
      ${CMAKE_SOURCE_DIR}/src/*.cpp
      ${CMAKE_SOURCE_DIR}/tests/*.cpp
    )
    add_custom_target(tidy
      COMMAND ${CLANG_TIDY} -p ${CMAKE_BINARY_DIR} --quiet ${TIDY_SOURCES}
      COMMENT "Running clang-tidy 23"
      VERBATIM
    )
  else()
    message(WARNING "Found ${CLANG_TIDY} (version ${CMAKE_MATCH_1}), need clang-tidy 23: tidy target disabled")
  endif()
else()
  message(STATUS "clang-tidy not found: tidy target disabled")
endif()
