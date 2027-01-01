# The native Mac app.

# GitHub's Macs have a virtual graphics chip that cannot trace rays. With this off, ordinary shaders do that work, which
# is slower: see engine/render/ray_tree.h. Nothing else about the game changes.
option(GE_RAY_TRACING "The graphics chip of this Mac can trace rays" ON)
set(can_draw ON)
if(NOT GE_RAY_TRACING)
  add_compile_definitions(GE_RAYS_BY_HAND=1)
  set(by_hand -include ${CMAKE_CURRENT_SOURCE_DIR}/metal/shaders/rays_by_hand.h)
  # The chip of GitHub's Intel Macs cannot draw the game at all. There everything is only compiled.
  if(NOT CMAKE_OSX_ARCHITECTURES STREQUAL arm64)
    set(can_draw OFF)
  endif()
else()
  add_compile_definitions(GE_RAYS_BY_HAND=0)
endif()

set(shader_dir ${CMAKE_CURRENT_SOURCE_DIR}/metal/shaders)
file(GLOB shader_headers CONFIGURE_DEPENDS ${shader_dir}/*.h)
file(GLOB shared_headers CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/engine/render/*.h)
list(APPEND shared_headers ${PROJECT_SOURCE_DIR}/engine/core/shader_compat.h)
set(airs)
foreach(name surface effects screen motion bake bend paint ui opening)
  set(air ${CMAKE_CURRENT_BINARY_DIR}/${name}.air)
  add_custom_command(
    OUTPUT ${air}
    COMMAND xcrun metal -std=metal3.2 -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET} -O2 -Wall -fpreserve-invariance -gline-tables-only -frecord-sources
            -I ${PROJECT_SOURCE_DIR}/engine -I ${shader_dir} -c ${shader_dir}/${name}.metal -o ${air}
    DEPENDS ${shader_dir}/${name}.metal ${shader_headers} ${shared_headers}
    VERBATIM)
  list(APPEND airs ${air})
endforeach()
set(metallib ${CMAKE_CURRENT_BINARY_DIR}/shaders.metallib)
add_custom_command(OUTPUT ${metallib} COMMAND xcrun metal -frecord-sources -o ${metallib} ${airs} DEPENDS ${airs} VERBATIM)
if(NOT GE_RAY_TRACING)  # The shader for the light once more, but tracing by hand.
  set(hand_library ${CMAKE_CURRENT_BINARY_DIR}/bake-by-hand.metallib)
  add_custom_command(OUTPUT ${hand_library}
    COMMAND xcrun metal -std=metal3.2 -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET} -O2 -Wall ${by_hand}
            -I ${PROJECT_SOURCE_DIR}/engine -I ${shader_dir} -o ${hand_library} ${shader_dir}/bake.metal
    DEPENDS ${shader_dir}/bake.metal ${shader_headers} ${shared_headers}
    VERBATIM)
endif()
set_source_files_properties(${metallib} ${hand_library} ${UI_ATLAS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources GENERATED TRUE)

# The icon in the Dock and Finder. art/logo/make.py makes its picture.
set(icon_files ${CMAKE_CURRENT_BINARY_DIR}/icon/Assets.car ${CMAKE_CURRENT_BINARY_DIR}/icon/AppIcon.icns)
add_custom_command(OUTPUT ${icon_files}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/icon
  COMMAND xcrun actool ${CMAKE_CURRENT_SOURCE_DIR}/AppIcon.icon --compile ${CMAKE_CURRENT_BINARY_DIR}/icon --app-icon AppIcon --platform macosx
          --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET} --output-partial-info-plist ${CMAKE_CURRENT_BINARY_DIR}/icon/icon.plist
          --output-format human-readable-text --warnings --errors
  DEPENDS AppIcon.icon/icon.json AppIcon.icon/Assets/icon.png VERBATIM)
set_source_files_properties(${icon_files} PROPERTIES MACOSX_PACKAGE_LOCATION Resources GENERATED TRUE)

add_executable(app MACOSX_BUNDLE app/main.mm app/chip_watch.mm app/game_window.mm app/host.mm app/input.mm app/offscreen.mm app/opening_view.mm
  app/pad_rumble.mm app/settings_check.mm audio/sound_output.mm audio/system_voice.mm metal/effects_renderer.mm metal/finish_painter.mm metal/light_file.mm
  metal/motion.mm metal/opening_film.mm metal/pictures.mm metal/renderer.mm metal/scene_images.mm metal/ui_renderer.mm metal/upscaling.mm
  ${metallib} ${hand_library} ${UI_ATLAS} ${icon_files})
add_dependencies(app ui_atlas_file)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(app PRIVATE GAME_NAME="${GAME_NAME}")
target_compile_options(app PRIVATE -fobjc-arc)
target_link_libraries(app PRIVATE game network ate compression "-framework AppKit" "-framework AVFAudio" "-framework AVFoundation" "-framework AudioToolbox"
  "-framework CoreAudio" "-framework CoreHaptics" "-framework GameController" "-framework ImageIO" "-framework IOKit" "-framework Metal"
  "-framework MetalFX" "-framework MetalKit" "-framework QuartzCore" "-framework UniformTypeIdentifiers")
set_target_properties(app PROPERTIES
  OUTPUT_NAME "${GAME_NAME}"
  MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in)

# The app reads maps, sounds and looks from inside itself. While developing, those are links to the repo and to the build.
set(links COMMAND ${CMAKE_COMMAND} -E create_symlink ${PROJECT_SOURCE_DIR}/content "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/content")
foreach(packed packed-pictures packed-light)
  list(APPEND links COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_CURRENT_BINARY_DIR}/${packed} "$<TARGET_BUNDLE_CONTENT_DIR:app>/Resources/${packed}")
endforeach()
add_custom_command(TARGET app POST_BUILD ${links} VERBATIM)

# macOS remembers an app's icon and Info.plist, and only looks again when the app itself has a new date. A build changes
# files inside the app and leaves that date alone. Xcode ends its builds with the same two steps. Now and then macOS does
# not let the date of a fresh app be changed. Only the icon's looks depend on it, so that does not stop a build.
set(lsregister /System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/app-shown.done
  COMMAND /bin/sh -c "touch \"$2\"; \"$1\" -f \"$2\"; true" sh ${lsregister} "$<TARGET_BUNDLE_DIR:app>"
  COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/app-shown.done
  DEPENDS app ${icon_files} Info.plist.in VERBATIM)
add_custom_target(app_shown ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/app-shown.done)

# Compresses the pictures of the models and of the interface. Only new ones are done, so this is slow the first time only.
file(GLOB_RECURSE models CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/content/*.glb ${PROJECT_SOURCE_DIR}/content/ui/pictures/*)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/packed-pictures.done
  COMMAND app --pack-pictures ${PROJECT_SOURCE_DIR}/content ${CMAKE_CURRENT_BINARY_DIR}/packed-pictures
  COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/packed-pictures.done
  DEPENDS ${models} metal/pictures.mm VERBATIM)
add_custom_target(packed_pictures ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/packed-pictures.done)
add_dependencies(packed_pictures app)

# Works out the light of each map. Only again when something changes that the light depends on, such as the map
# itself, its look or one of these shaders.
set(light_shaders ${shader_dir}/bake.metal ${shader_dir}/common.h ${PROJECT_SOURCE_DIR}/engine/render/gpu_types.h ${PROJECT_SOURCE_DIR}/engine/render/shading.h
  ${PROJECT_SOURCE_DIR}/engine/core/shader_compat.h)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${light_shaders})
set(light_hashes)
foreach(shader ${light_shaders})
  file(SHA256 ${shader} hash)
  string(APPEND light_hashes ${hash})
endforeach()
string(SHA256 light_hash "${light_hashes}")
set_source_files_properties(metal/light_file.mm PROPERTIES COMPILE_DEFINITIONS GE_LIGHT_SHADERS="${light_hash}")
file(GLOB place_files CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/content/maps/*/map.* ${PROJECT_SOURCE_DIR}/content/looks/*.json)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/packed-light.done
  COMMAND app --pack-light ${PROJECT_SOURCE_DIR}/content ${CMAKE_CURRENT_BINARY_DIR}/packed-light
  COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/packed-light.done
  DEPENDS app ${place_files} ${CMAKE_CURRENT_BINARY_DIR}/packed-pictures.done VERBATIM)
if(can_draw)
  set(always ALL)
endif()
add_custom_target(packed_light ${always} DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/packed-light.done)
add_dependencies(packed_light packed_pictures)

# --- Tests ---
# Builds every shader as the app does when it starts, to see that they fit the code that draws with them.
add_test(NAME mac_shaders COMMAND app --shader-check)
set_tests_properties(mac_shaders PROPERTIES SKIP_RETURN_CODE 77)
# From the first screen into the game with real events: walks, looks around, pauses. Opens the window behind all others.
add_test(NAME mac_play COMMAND app --play-test)
# Starts the game with the studio's film, and once more with a key that skips the film.
add_test(NAME mac_opening COMMAND app --opening-test --opening first)
add_test(NAME mac_opening_skipped COMMAND app --opening-test skip --opening first)
# Draws a few plain shapes at each time of day and compares their colours with the numbers they should have.
add_test(NAME mac_light COMMAND app --light-check)
# Looks around the plaza for patches that came out black.
add_test(NAME mac_plaza COMMAND app --plaza-check)
# Draws the plaza with each of the graphics settings, to see that they do what they say.
add_test(NAME mac_settings COMMAND app --settings-check)
set(drawing mac_play mac_opening mac_opening_skipped mac_light mac_plaza mac_settings)
set_tests_properties(${drawing} PROPERTIES TIMEOUT 300)
set_tests_properties(mac_play mac_opening mac_opening_skipped PROPERTIES RUN_SERIAL TRUE)  # They play in real time.
if(NOT can_draw)
  set_tests_properties(${drawing} PROPERTIES DISABLED TRUE)  # ctest lists them as not run.
endif()

# Opens the sound output for a moment, in silence, and checks its pace. Has the Mac's voice read a few lines, in silence.
foreach(part sound_output system_voice)
  add_executable(${part}_test audio/${part}_test.mm audio/${part}.mm)
  target_include_directories(${part}_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/engine/tests)
  target_compile_options(${part}_test PRIVATE -fobjc-arc)
  target_link_libraries(${part}_test PRIVATE engine "-framework AVFAudio" "-framework AudioToolbox" "-framework CoreAudio" "-framework Foundation")
  add_test(NAME mac_${part} COMMAND ${part}_test)
endforeach()
set_tests_properties(mac_sound_output PROPERTIES RUN_SERIAL TRUE)  # A busy machine falls behind the pace it measures.
set_tests_properties(mac_system_voice PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400)
