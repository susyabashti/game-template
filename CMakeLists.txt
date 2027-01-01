cmake_minimum_required(VERSION 3.28)
include(game.cmake)

set(CMAKE_OSX_DEPLOYMENT_TARGET 26.0 CACHE STRING "Oldest macOS the game runs on")
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Apple silicon only")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

project(Game VERSION ${GAME_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_options(-Wall -Wextra -Wshadow)
add_compile_options(-ffp-contract=off)  # Apple silicon would round some sums differently, and a round must play out the same everywhere.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
  add_compile_options(-Wno-missing-field-initializers)  # Others also warn about fields left out by name, which is fine.
endif()
enable_testing()

add_subdirectory(engine)   # Knows nothing about any game.
add_subdirectory(game)     # This game: rules, screens, sounds. Knows nothing about any system.
add_subdirectory(tools/ui_atlas)
add_subdirectory(platforms/common)
add_subdirectory(platforms/server)
if(APPLE)
  enable_language(OBJCXX)
  add_subdirectory(platforms/macos)
endif()
