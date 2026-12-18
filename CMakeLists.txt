cmake_minimum_required(VERSION 3.20)
project(elle VERSION 0.1.0 LANGUAGES CXX)

option(BUILD_TESTS "Build tests" ON)

# Language Standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Build type
# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Compiler flags
if(MSVC)
  add_compile_options(
    /W4                 # High warning level
    /WX                 # Warnings as errors
    /permissive-        # Strict conformance
    /wd4100             # TODO: Remove later in development
    /Zc:preprocessor    # Allow __VA_OPT__
  )
  # Static link the MSVC runtime
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
  # GCC / Clang (Linux and MinGW on Windows)
  add_compile_options(
    -Wall                   # Warnings as errors
    -Wextra                 # More warnings
    -Wpedantic              # More warnings
    -fno-exceptions         # Disable exceptions
    -fno-rtti               # Disable RTTI
    -Wno-unused-parameter   # TODO: Remove later in development
  )
  # Release: optimize for speed; strip symbols for distribution
  add_compile_options("$<$<CONFIG:Release>:-O2>")
  add_compile_options("$<$<CONFIG:Release>:-DNDEBUG>")
  # Debug: no optimization, full debug info
  add_compile_options("$<$<CONFIG:Debug>:-O0>")
  add_compile_options("$<$<CONFIG:Debug>:-g>")
  # Static link standard libraries
  if(UNIX AND NOT APPLE)
    set(STATIC_LINK_FLAGS "-static-libgcc -static-libstdc++")
  endif()
endif()

# Engine version
add_compile_definitions(
  ENGINE_VERSION="${CMAKE_PROJECT_VERSION}"
  ENGINE_VERSION_MAJOR=${CMAKE_PROJECT_VERSION_MAJOR}
  ENGINE_VERSION_MINOR=${CMAKE_PROJECT_VERSION_MINOR}
  ENGINE_VERSION_PATCH=${CMAKE_PROJECT_VERSION_PATCH}
)

# Platform
if(WIN32)
    add_compile_definitions(PLATFORM_WINDOWS)
elseif(UNIX)
    add_compile_definitions(PLATFORM_LINUX)
endif()

# Render backend
# Default is OpenGL
option(RENDER_OPENGL "Build with OpenGL renderer" ON)
if(RENDER_OPENGL)
  set(RENDER_BACKEND_NAME OpenGL)
  message(STATUS "Renderer: OpenGL (SDL3)")
endif()

set(BACKEND_COUNT 0)
if(RENDER_OPENGL)
  math(EXPR BACKEND_COUNT "${BACKEND_COUNT} + 1")
endif()

if(BACKEND_COUNT GREATER 1)
  message(FATAL_ERROR "Only one render backend can be enabled at a time")
endif()

add_compile_definitions(RENDER_BACKEND="${RENDER_BACKEND_NAME}")

# Engine library
add_subdirectory(src)

# Tests
if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# Style
find_program(CLANG_FORMAT clang-format)
if (CLANG_FORMAT)
  file(GLOB_RECURSE ALL_SOURCE_FILES src/*.cpp src/*.c include/*.h)
  add_custom_target(format COMMAND ${CLANG_FORMAT} -i ${ALL_SOURCE_FILES} COMMENT "Running clang-format")
endif()
