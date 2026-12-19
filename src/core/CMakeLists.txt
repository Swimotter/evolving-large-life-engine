add_library(core STATIC
  log.cpp
)

target_include_directories(core PUBLIC
  ${CMAKE_SOURCE_DIR}/include
)
target_include_directories(core PRIVATE
  ${CMAKE_SOURCE_DIR}/src
)
