# The rules on their own, for a machine without a screen. Also runs on Linux.
add_executable(game_server main.cpp)
set_target_properties(game_server PROPERTIES OUTPUT_NAME ${GAME_FILE}Server)
target_compile_definitions(game_server PRIVATE GE_CONTENT="${PROJECT_SOURCE_DIR}/content")
target_link_libraries(game_server PRIVATE game network)
