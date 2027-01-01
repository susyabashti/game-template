# What every platform shares but that has to call the operating system.
include(network/dependencies.cmake)
add_library(network STATIC
  network/invite.cpp
  network/online.cpp
  network/socket_link.cpp)
target_include_directories(network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Two games never answer each other, even at the same address.
target_compile_definitions(network PRIVATE GAME_BUNDLE="${GAME_BUNDLE}")
target_link_libraries(network PUBLIC engine PRIVATE netcode)

add_executable(network_tests tests/network_tests.cpp)
target_include_directories(network_tests PRIVATE ${PROJECT_SOURCE_DIR}/engine/tests)
target_compile_definitions(network_tests PRIVATE GE_CONTENT="${PROJECT_SOURCE_DIR}/content")
target_link_libraries(network_tests PRIVATE game network)
add_test(NAME network COMMAND network_tests)
