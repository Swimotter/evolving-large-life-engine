cmake_minimum_required(VERSION 3.20)

add_library(core STATIC
  log.cpp
)

target_include_directories(core PUBLIC
  ${CMAKE_SOURCE_DIR}/include
)
