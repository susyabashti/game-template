# What every game of ours is built on. Plain C++20 with no platform dependencies.
#
# It sees only its own folder, so it can never include anything from a game.
include(dependencies.cmake)

file(GLOB_RECURSE engine_files CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
list(FILTER engine_files EXCLUDE REGEX "/tests/")
add_library(engine STATIC ${engine_files})
target_include_directories(engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(engine PUBLIC Jolt Threads::Threads PRIVATE stb_vorbis)

# One program for each part: tests/<part>_tests.cpp.
foreach(part render maps models movement water effects picture opening audio interface net)
  if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/${part}_tests.cpp)
    continue()
  endif()
  add_executable(engine_${part}_tests tests/${part}_tests.cpp)
  target_compile_definitions(engine_${part}_tests PRIVATE GE_CONTENT="${PROJECT_SOURCE_DIR}/content" GE_UI_ATLAS="${PROJECT_BINARY_DIR}/tools/ui_atlas/ui.atlas")
  target_link_libraries(engine_${part}_tests PRIVATE engine)
  add_test(NAME engine-${part} COMMAND engine_${part}_tests)
endforeach()
if(TARGET engine_interface_tests)
  add_dependencies(engine_interface_tests ui_atlas_file)
endif()
