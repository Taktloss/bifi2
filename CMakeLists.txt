cmake_minimum_required(VERSION 3.24)
project(bifi2 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BIFI_BUILD_TESTS "Build unit tests" ON)

if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Data layer: reading the user's original files (no game data is part of this project).
add_library(bifi_data STATIC
  src/data/crc32.cpp
  src/data/implode.cpp
  src/data/pak.cpp
  src/data/dosexe.cpp
)
target_include_directories(bifi_data PUBLIC src)

if(BIFI_BUILD_TESTS)
  enable_testing()
  add_executable(bifi_tests
    tests/test_main.cpp
    tests/test_data.cpp
  )
  target_link_libraries(bifi_tests PRIVATE bifi_data)
  add_test(NAME bifi_tests COMMAND bifi_tests)
endif()
