cmake_minimum_required(VERSION 3.10)
project(AbyssDelve CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/utf-8 /W4)
else()
  add_compile_options(-Wall -Wextra -O2)
endif()

add_executable(abyss
  src/main.cpp
  src/terminal.cpp
  src/map.cpp
  src/meta.cpp
  src/game.cpp
)
