cmake_minimum_required(VERSION 3.20)

add_subdirectory(core)

# Executable
add_executable(elle
  main.cpp
)

target_link_libraries(elle PRIVATE
  core
)
