cmake_minimum_required(VERSION 3.20)
project(biohazard_outbreak_mac VERSION 0.4.0 LANGUAGES C CXX)

# A compiler cache, when ccache is installed: the generated game code is the same in every worktree, so a build that changes only the
# hooks reuses the rest (set BH_NO_CCACHE in the environment to leave it off)
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM AND NOT DEFINED ENV{BH_NO_CCACHE})
    set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
endif()

set(CMAKE_CXX_STANDARD 20)

# Windows, built with MinGW-w64 (docs/building-windows.md): the C and C++ runtimes and winpthreads linked into each program
# (the runtime does it for the programs built on it; this for the tests too), so a game's folder needs only SDL3.dll beside it. The disc's recompile (Python) runs on the build machine either way
if(MINGW)
    string(APPEND CMAKE_EXE_LINKER_FLAGS " -static")
endif()

# The runtime: its folder in this repository, or a checkout of its own next to it
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/ps2-native-runtime/CMakeLists.txt)
    set(PS2_RUNTIME_DEFAULT ${CMAKE_CURRENT_SOURCE_DIR}/ps2-native-runtime)
else()
    set(PS2_RUNTIME_DEFAULT ${CMAKE_CURRENT_SOURCE_DIR}/../ps2-native-runtime)
endif()
set(PS2_RUNTIME_DIR ${PS2_RUNTIME_DEFAULT} CACHE PATH "ps2-native-runtime's folder")
add_subdirectory(${PS2_RUNTIME_DIR} ps2-native-runtime)

# The partners' AI (src/partner_ai.h), both games'
set(PARTNER_AI_SOURCES src/partner_ai.cpp src/partner_ai_brain.cpp src/partner_ai_world.cpp src/partner_ai_telemetry.cpp src/partner_ai_options.cpp src/inventory_size.cpp)
# The community mods (src/mods.h): the Modern and first-person cameras and the cheats
set(MODS_SOURCES src/mods.cpp src/converted_movies.cpp src/mod_settings.cpp src/original.cpp src/packs.cpp src/language.cpp src/native_settings.cpp src/costumes.cpp src/extra_characters.cpp src/rules.cpp src/saves.cpp src/save_card.cpp src/save_file.cpp src/save_slots.cpp src/stats.cpp src/report.cpp src/run_timer.cpp src/controller.cpp src/hud.cpp src/perf_counter.cpp src/game_pad.cpp src/cheats.cpp src/first_person.cpp src/modern_camera.cpp src/modern_camera_config.cpp src/modern_camera_game.cpp src/restroom_mirrors.cpp src/sound_mix.cpp src/narrator.cpp src/audio_cues.cpp src/jukebox.cpp src/first_person_aim.cpp src/rules_hooks.cpp src/classic_controls.cpp src/comfort.cpp src/comfort_readout.cpp src/comfort_pause.cpp src/comfort_skip.cpp src/comfort_remember.cpp src/comfort_unlock.cpp src/comfort_quickturn.cpp src/comfort_door.cpp src/comfort_fades.cpp src/comfort_loading.cpp src/comfort_enemies.cpp src/comfort_fast.cpp src/comfort_recording.cpp src/comfort_screenshot.cpp src/comfort_bindings.cpp src/comfort_subtitle.cpp src/native_online.cpp src/online_room.cpp src/online_room_panel.cpp src/online_preview.cpp src/hints.cpp src/rule_sets.cpp src/comfort_world.cpp src/comfort_aim.cpp src/comfort_partners.cpp src/pc_input.cpp src/world_view.cpp src/item_drop.cpp src/photo.cpp src/photo_camera.cpp src/shadow_quality.cpp src/hud_layout.cpp src/comfort_rooms.cpp src/saving_time.cpp
                 src/modern_camera_rig.cpp)

# The partners' AI decisions' tests (no disc needed): ctest, or build/partner_ai_brain_test
enable_testing()
add_executable(partner_ai_brain_test tests/partner_ai_brain_test.cpp src/partner_ai_brain.cpp)
target_include_directories(partner_ai_brain_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME partner_ai_brain COMMAND partner_ai_brain_test)
# The gamepad's controls and what the PS2's are put on, against SDL's virtual joysticks (no gamepad needed)
find_package(SDL3 REQUIRED CONFIG)
add_executable(pad_map_test tests/pad_map_test.cpp ${PS2_RUNTIME_DIR}/runtime/src/padmap.cpp)
target_include_directories(pad_map_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/src)
target_link_libraries(pad_map_test PRIVATE SDL3::SDL3)
add_test(NAME pad_map COMMAND pad_map_test)
set_tests_properties(pad_map PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
# Interface size and High contrast text's arithmetic (src/hud_layout.h)
add_executable(hud_layout_test tests/hud_layout_test.cpp src/hud_layout.cpp)
target_include_directories(hud_layout_test PRIVATE src)
add_test(NAME hud_layout COMMAND hud_layout_test)
# The Modern camera's rig (no disc needed)
add_executable(modern_camera_rig_test tests/modern_camera_rig_test.cpp src/modern_camera_rig.cpp)
target_include_directories(modern_camera_rig_test PRIVATE src)
add_test(NAME modern_camera_rig COMMAND modern_camera_rig_test)
# What the saving-time options decide (no disc needed)
add_executable(saving_time_test tests/saving_time_test.cpp src/saving_time.cpp)
target_include_directories(saving_time_test PRIVATE src)
add_test(NAME saving_time COMMAND saving_time_test)
# 60 fps animation's halfway placements (no disc needed)
add_executable(sixty_fps_blend_test tests/sixty_fps_blend_test.cpp src/sixty_fps_blend.cpp)
target_include_directories(sixty_fps_blend_test PRIVATE src)
add_test(NAME sixty_fps_blend COMMAND sixty_fps_blend_test)
# Converted movies (the runtime's ps2/movie.h): the list, the schedule, the file reader, the game's picture layout and the player
add_executable(converted_movies_test tests/converted_movies_test.cpp ${PS2_RUNTIME_DIR}/runtime/src/ipu/colour.cpp)
target_include_directories(converted_movies_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/include ${PS2_RUNTIME_DIR}/runtime/src)
target_link_libraries(converted_movies_test PRIVATE ps2movie)
target_compile_definitions(converted_movies_test PRIVATE MOVIE_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/movies")
add_test(NAME converted_movies COMMAND converted_movies_test)
# The movie converter (tools/convert_movies.py); its converting checks need ffmpeg with SVT-AV1 and are skipped without it
add_test(NAME convert_movies COMMAND ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_convert_movies.py)
# The sound's path to the device (the runtime's sound/ring.h, gaps.h, surround.h)
add_executable(sound_output_test tests/sound_output_test.cpp)
target_include_directories(sound_output_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/src)
add_test(NAME sound_output COMMAND sound_output_test)
# The sound output as the runtime runs it, on SDL's silent "dummy" device (the runtime's tests/sound/main.cpp); it takes about
# seven seconds of real time. Built with the tests: it is one of the runtime's own targets
set_target_properties(ps2_sound_device_test PROPERTIES EXCLUDE_FROM_ALL FALSE)
add_test(NAME sound_device COMMAND ps2_sound_device_test)
# The sound levels' gains (no disc needed)
add_executable(sound_mix_test tests/sound_mix_test.cpp)
target_include_directories(sound_mix_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME sound_mix COMMAND sound_mix_test)
add_executable(adaptive_vsync_test tests/adaptive_vsync_test.cpp)
target_include_directories(adaptive_vsync_test PRIVATE ps2-native-runtime/runtime/src)
add_test(NAME adaptive_vsync COMMAND adaptive_vsync_test)
# The wait that keeps the game's thread from running ahead of a slow render thread
add_executable(render_pace_test tests/render_pace_test.cpp)
target_include_directories(render_pace_test PRIVATE ps2-native-runtime/runtime/src)
add_test(NAME render_pace COMMAND render_pace_test)
# The renderer's records of the CPU's rectangle writes: one a picture, however often it is uploaded again
add_executable(partial_writes_test tests/partial_writes_test.cpp)
target_include_directories(partial_writes_test PRIVATE ps2-native-runtime/hw/hw)
add_test(NAME partial_writes COMMAND partial_writes_test)
# A ray against a room's collision triangles (no disc needed: the bar's own triangles are in the test)
add_executable(collision_ray_test tests/collision_ray_test.cpp src/collision_ray.cpp)
target_include_directories(collision_ray_test PRIVATE src)
add_test(NAME collision_ray COMMAND collision_ray_test)
# The plain save files: the card image's file system, the save file's format, the import, backups, and writes cut short (no disc needed)
add_executable(save_files_test tests/save_files_test.cpp src/save_card.cpp src/save_file.cpp src/save_slots.cpp)
target_include_directories(save_files_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME save_files COMMAND save_files_test)
# Unlock everything stays out of the player's save (no disc needed)
add_executable(comfort_unlock_test tests/comfort_unlock_test.cpp src/comfort_unlock.cpp)
target_include_directories(comfort_unlock_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME comfort_unlock COMMAND comfort_unlock_test)
# The Saves tab keeping saves as files, against stand-ins for the runtime (a Mac and Linux check: it uses setenv, which MinGW lacks)
if(NOT WIN32)
    add_executable(saves_tab_test tests/saves_tab_test.cpp src/saves.cpp src/save_card.cpp src/save_file.cpp src/save_slots.cpp)
    target_include_directories(saves_tab_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
    add_test(NAME saves_tab COMMAND saves_tab_test)
endif()
# The Vulkan device on whatever Vulkan the machine has (lavapipe in the Linux VM), the validation layer on: exit code 77 is a skip
# (no Vulkan here), anything else that isn't 0 a failure (ps2-native-runtime/docs/vulkan.md)
if(PS2_VULKAN)
    add_executable(vulkan_device_test tests/vulkan_device_test.cpp)
    target_link_libraries(vulkan_device_test PRIVATE ps2hw)
    add_test(NAME vulkan_device COMMAND vulkan_device_test)
    set_tests_properties(vulkan_device PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1")
    # The same through SDL's own Vulkan loading (SDL's offscreen video driver: no display needed)
    add_test(NAME vulkan_device_sdl COMMAND vulkan_device_test --sdl-video)
    set_tests_properties(vulkan_device_sdl PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1;SDL_VIDEODRIVER=offscreen")
    # The refusals, run for real: no path left (every capability hidden), and a forced path the GPU has not (the pixel interlock
    # hidden, then asked for): the renderer's device refuses and says why, the one the tests use starts and refuses a draw
    add_test(NAME vulkan_refusal COMMAND vulkan_device_test --refusal "can't write its targets")
    set_tests_properties(vulkan_refusal PROPERTIES SKIP_RETURN_CODE 77
                         ENVIRONMENT "PS2_VULKAN_VALIDATION=1;PS2_VULKAN_HIDE=interlock,attachment,stores")
    add_test(NAME vulkan_refusal_forced COMMAND vulkan_device_test --refusal "can't do that path")
    set_tests_properties(vulkan_refusal_forced PROPERTIES SKIP_RETURN_CODE 77
                         ENVIRONMENT "PS2_VULKAN_VALIDATION=1;PS2_VULKAN_HIDE=interlock;PS2_VULKAN_BLEND=interlock")
    # The barrier tracker's decisions and the memory sub-allocator, no GPU needed
    add_executable(vulkan_barriers_test tests/vulkan_barriers_test.cpp)
    target_link_libraries(vulkan_barriers_test PRIVATE ps2hw)
    add_test(NAME vulkan_barriers COMMAND vulkan_barriers_test)
    add_executable(vulkan_allocator_test tests/vulkan_allocator_test.cpp)
    target_link_libraries(vulkan_allocator_test PRIVATE ps2hw)
    add_test(NAME vulkan_allocator COMMAND vulkan_allocator_test)
    # The choice of the blending path (which path for which GPU, the vendor table, the forced and hidden lists): lists in, a path out
    add_executable(vulkan_blend_test tests/vulkan_blend_test.cpp)
    target_link_libraries(vulkan_blend_test PRIVATE ps2hw)
    add_test(NAME vulkan_blend COMMAND vulkan_blend_test)
    # Step V2: targets, copies, the command buffer ring and memory; GS memory against the CPU's layouts; textures against the CPU's
    # decode. Step V3: drawing against the software GS. Each on the machine's Vulkan with the validation layer on (exit code 77 is
    # a skip)
    foreach(name vulkan_target vulkan_memory vulkan_texture vulkan_draw)
        add_executable(${name}_test tests/${name}_test.cpp)
        target_link_libraries(${name}_test PRIVATE ps2hw)
        add_test(NAME ${name} COMMAND ${name}_test)
        set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1")
    endforeach()
    # Step V5, part b: the pipeline cache file written, read back, and refused when it is not this GPU's; the draw with specialised
    # pipelines made as the draws need them
    add_executable(vulkan_pipeline_cache_test tests/vulkan_pipeline_cache_test.cpp)
    target_link_libraries(vulkan_pipeline_cache_test PRIVATE ps2hw)
    add_test(NAME vulkan_pipeline_cache COMMAND vulkan_pipeline_cache_test)
    set_tests_properties(vulkan_pipeline_cache PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1")
    foreach(mode sync off)
        add_test(NAME vulkan_draw_specialise_${mode} COMMAND vulkan_draw_test --only specialise)
        set_tests_properties(vulkan_draw_specialise_${mode} PROPERTIES SKIP_RETURN_CODE 77
                             ENVIRONMENT "PS2_VULKAN_VALIDATION=1;PS2_VULKAN_SPECIALISE=${mode}")
    endforeach()
    # Step V5, part d: the committed SPIR-V (hw/hw/shaders/vulkan/generated) is made from the shader sources as they are, and, where this
    # build has glslc and the same version made the committed file, is what glslc makes. No GPU needed
    add_test(NAME vulkan_shaders_fresh COMMAND ${CMAKE_COMMAND}
        -DCOMMITTED=${PS2_RUNTIME_DIR}/hw/hw/shaders/vulkan/generated/vulkanshaders.cpp
        -DSHADER_DIR=${PS2_RUNTIME_DIR}/hw/hw/shaders/vulkan -DEMBED_SCRIPT=${PS2_RUNTIME_DIR}/cmake/embed_spirv.cmake
        -DBUILT=${CMAKE_BINARY_DIR}/ps2-native-runtime/vulkanshaders.cpp
        -P ${PS2_RUNTIME_DIR}/cmake/check_vulkan_shaders.cmake)
    # Step V5, part c: the ways Vulkan can be missing or can stop (nothing may crash; each says why and OpenGL draws): no loader, no
    # driver, and the graphics card lost in the middle of a run
    add_test(NAME vulkan_unavailable_loader COMMAND vulkan_device_test --unavailable "no Vulkan loader")
    set_tests_properties(vulkan_unavailable_loader PROPERTIES ENVIRONMENT "PS2_VULKAN_LIBRARY=libvulkan_that_is_not_there.so.9")
    add_test(NAME vulkan_unavailable_driver COMMAND vulkan_device_test --unavailable "no Vulkan driver")
    set_tests_properties(vulkan_unavailable_driver PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_ICD_FILENAMES=/nonexistent/no_icd.json;VK_DRIVER_FILES=/nonexistent/no_icd.json")
    add_executable(vulkan_lost_test tests/vulkan_lost_test.cpp)
    target_link_libraries(vulkan_lost_test PRIVATE ps2hw)
    add_test(NAME vulkan_lost COMMAND vulkan_lost_test)
    set_tests_properties(vulkan_lost PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 ENVIRONMENT "PS2_VULKAN_VALIDATION=1")
    # Step V5: the draw on each blending path in turn (PS2_VULKAN_BLEND forces it; the test fails if the device took another)
    foreach(path attachment feedback copy)
        add_test(NAME vulkan_draw_${path} COMMAND vulkan_draw_test)
        set_tests_properties(vulkan_draw_${path} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1;PS2_VULKAN_BLEND=${path}")
    endforeach()
    # Step V4: the window's presenter drawn offscreen against a CPU reference (the presenter's own files, with a few stand-ins for what
    # the program around them is: its log and its menus)
    add_executable(vulkan_present_test tests/vulkan_present_test.cpp ${PS2_RUNTIME_DIR}/runtime/src/presentvk.cpp
                   ${PS2_RUNTIME_DIR}/runtime/src/ui/overlayvk.cpp)
    target_include_directories(vulkan_present_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/src ${PS2_RUNTIME_DIR}/runtime/include)
    target_link_libraries(vulkan_present_test PRIVATE ps2hw)
    add_test(NAME vulkan_present COMMAND vulkan_present_test)
    set_tests_properties(vulkan_present PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1")
    # The swapchain on a headless surface (SDL's offscreen video driver: no display needed, nothing on show)
    add_test(NAME vulkan_present_swapchain COMMAND vulkan_present_test --swapchain 160x120)
    set_tests_properties(vulkan_present_swapchain PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "PS2_VULKAN_VALIDATION=1;SDL_VIDEODRIVER=offscreen")
endif()
# The native screens drawn without a game (tests/ui_preview.cpp, tools/ui_render.py): the screens' drawing code against a settings model read from a file
# (a development tool for the Mac: it uses setenv, which MinGW lacks)
if(NOT WIN32)
    add_executable(ui_preview tests/ui_preview.cpp src/native_settings.cpp src/mod_settings.cpp src/original.cpp)
    target_include_directories(ui_preview PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
endif()

# The online room directory (src/online_protocol.h): its messages, sockets, server and client, and the mock server the Online screens are tried against
add_library(online_core STATIC src/online_protocol.cpp src/online_socket.cpp src/online_pump.cpp src/online_server.cpp src/online_client.cpp src/online_session.cpp src/online_lan.cpp src/online_upnp.cpp src/online_code.cpp src/online_rankings.cpp src/lobby_wire.cpp src/lobby_server.cpp src/game_relay.cpp src/lobby_host.cpp src/online_control.cpp src/relay_link.cpp)
target_include_directories(online_core PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(online_core PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(online_core PUBLIC ws2_32)
endif()
add_executable(online_protocol_test tests/online_protocol_test.cpp)
target_link_libraries(online_protocol_test PRIVATE online_core)
add_test(NAME online_protocol COMMAND online_protocol_test)
add_executable(online_pump_test tests/online_pump_test.cpp)
target_link_libraries(online_pump_test PRIVATE online_core)
add_test(NAME online_pump COMMAND online_pump_test)
add_executable(lobby_guard_test tests/lobby_guard_test.cpp)
target_include_directories(lobby_guard_test PRIVATE tests)
target_link_libraries(lobby_guard_test PRIVATE online_core)
add_test(NAME lobby_guard COMMAND lobby_guard_test)
add_executable(relay_link_test tests/relay_link_test.cpp)
target_link_libraries(relay_link_test PRIVATE online_core)
add_test(NAME relay_link COMMAND relay_link_test)
add_executable(online_directory_test tests/online_directory_test.cpp)
target_link_libraries(online_directory_test PRIVATE online_core)
add_test(NAME online_directory COMMAND online_directory_test)
# (the session test makes a temporary folder with mkdtemp: not built for Windows)
if(NOT WIN32)
    add_executable(online_session_test tests/online_session_test.cpp)
    target_link_libraries(online_session_test PRIVATE online_core)
    add_test(NAME online_session COMMAND online_session_test)
endif()
# The Original gate (src/original.h): every row read as the PS2 game's value while it is on, the player's own choices kept
add_executable(original_test tests/original_test.cpp src/original.cpp src/mod_settings.cpp src/rules.cpp src/classic_controls.cpp)
target_include_directories(original_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME original COMMAND original_test)
# The Shadow quality row (src/shadow_quality.h): its choices, what the renderer is told, and the Original gate holding it
add_executable(shadow_quality_test tests/shadow_quality_test.cpp src/shadow_quality.cpp src/mod_settings.cpp src/original.cpp)
target_include_directories(shadow_quality_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME shadow_quality COMMAND shadow_quality_test)
# The drop shadows' pass as the game sends it, drawn by the software GS and the Metal renderer (the runtime's
# runtime/tests/shadow/main.cpp): no game and no window; skipped where there is no Metal renderer
if(APPLE)
    set_target_properties(ps2_shadow_pass_test PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME shadow_pass COMMAND ps2_shadow_pass_test)
    set_tests_properties(shadow_pass PROPERTIES SKIP_RETURN_CODE 77)
endif()
# Instant menu fades and fast loading (src/comfort_fades.cpp, src/comfort_loading.cpp): each with its row, neither under the Original gate
# The mouse and keyboard work of 24 December: gestures and the item drop plan, the room-to-picture arithmetic, the weapon wheel, the
# hold latch, and the three control schemes
add_executable(pointer_gesture_test tests/pointer_gesture_test.cpp src/item_drop.cpp)
target_include_directories(pointer_gesture_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME pointer_gesture COMMAND pointer_gesture_test)
# The menus' pictures shown a step sooner, and the PS2's order in play and in a Classic scenario (no disc needed)
add_executable(menu_pictures_test tests/menu_pictures_test.cpp src/menu_pictures.cpp)
target_include_directories(menu_pictures_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME menu_pictures COMMAND menu_pictures_test)
add_executable(pointer_test tests/pointer_test.cpp src/pointer.cpp)
target_include_directories(pointer_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME pointer COMMAND pointer_test)
add_executable(world_view_test tests/world_view_test.cpp src/world_view.cpp)
target_include_directories(world_view_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/src)
add_test(NAME world_view COMMAND world_view_test)
add_executable(control_scheme_test tests/control_scheme_test.cpp src/classic_controls.cpp src/mod_settings.cpp src/original.cpp)
target_include_directories(control_scheme_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME control_scheme COMMAND control_scheme_test)
add_executable(comfort_saving_time_test tests/comfort_saving_time_test.cpp src/comfort_fades.cpp src/comfort_loading.cpp src/mod_settings.cpp src/original.cpp)
target_include_directories(comfort_saving_time_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME comfort_saving_time COMMAND comfort_saving_time_test)
# The dark box behind the subtitles (src/comfort_subtitle.cpp): drawn at the HUD's frame, under the row and the Original gate
add_executable(comfort_subtitle_test tests/comfort_subtitle_test.cpp src/comfort_subtitle.cpp src/hud_layout.cpp src/mod_settings.cpp src/original.cpp)
target_include_directories(comfort_subtitle_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME comfort_subtitle COMMAND comfort_subtitle_test)
# Photo mode's free camera (src/photo_camera.h): pure geometry, no disc needed
add_executable(photo_camera_test tests/photo_camera_test.cpp src/photo_camera.cpp src/modern_camera_rig.cpp)
target_include_directories(photo_camera_test PRIVATE src)
add_test(NAME photo_camera COMMAND photo_camera_test)
# Photo mode driven frame by frame, the game's side stood in for (no disc needed)
add_executable(photo_test tests/photo_test.cpp src/photo.cpp src/photo_camera.cpp src/modern_camera_rig.cpp src/mod_settings.cpp src/original.cpp)
target_include_directories(photo_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME photo COMMAND photo_test)
# The Display tab's Look row (the runtime's ui/look.h): what each look sets, and Custom when a row is changed after
add_executable(look_test tests/look_test.cpp ${PS2_RUNTIME_DIR}/runtime/src/ui/look.cpp)
target_include_directories(look_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/src)
add_test(NAME look COMMAND look_test)
# Which tab each setting is on (the runtime's ui/menulayout.h): no row is lost, Advanced and the reset are last, a reset puts every row back
add_executable(menu_layout_test tests/menu_layout_test.cpp ${PS2_RUNTIME_DIR}/runtime/src/ui/menulayout.cpp)
target_include_directories(menu_layout_test PRIVATE ${PS2_RUNTIME_DIR}/runtime/src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME menu_layout COMMAND menu_layout_test)
add_executable(rules_room_test tests/rules_room_test.cpp src/rules.cpp)
target_include_directories(rules_room_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME rules_room COMMAND rules_room_test)
add_executable(online_lan_test tests/online_lan_test.cpp)
target_link_libraries(online_lan_test PRIVATE online_core)
add_test(NAME online_lan COMMAND online_lan_test)
add_executable(online_upnp_test tests/online_upnp_test.cpp)
target_link_libraries(online_upnp_test PRIVATE online_core)
add_test(NAME online_upnp COMMAND online_upnp_test)
# The Online screens driven frame by frame against a directory server on the loopback, the game's drawing and input stood in for (no disc)
if(NOT WIN32)
    add_executable(native_online_test tests/native_online_test.cpp src/native_online.cpp src/online_preview.cpp src/rules.cpp)
    target_include_directories(native_online_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
    target_link_libraries(native_online_test PRIVATE online_core)
    add_test(NAME native_online COMMAND native_online_test)
    add_executable(native_online_audit_test tests/native_online_audit_test.cpp src/native_online.cpp src/online_preview.cpp src/rules.cpp)
    target_include_directories(native_online_audit_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
    target_link_libraries(native_online_audit_test PRIVATE online_core)
    add_test(NAME native_online_audit COMMAND native_online_audit_test)
    add_executable(native_online_returning_test tests/native_online_returning_test.cpp src/native_online.cpp src/online_preview.cpp src/rules.cpp)
    target_include_directories(native_online_returning_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
    target_link_libraries(native_online_returning_test PRIVATE online_core)
    add_test(NAME native_online_returning COMMAND native_online_returning_test)
endif()
add_executable(online_waiting_room_test tests/online_waiting_room_test.cpp)
target_link_libraries(online_waiting_room_test PRIVATE online_core)
add_test(NAME online_waiting_room COMMAND online_waiting_room_test)
add_executable(online_code_test tests/online_code_test.cpp)
target_link_libraries(online_code_test PRIVATE online_core)
add_test(NAME online_code COMMAND online_code_test)
add_executable(online_rankings_test tests/online_rankings_test.cpp)
target_link_libraries(online_rankings_test PRIVATE online_core)
add_test(NAME online_rankings COMMAND online_rankings_test)
add_executable(online_rankings_server_test tests/online_rankings_server_test.cpp)
target_link_libraries(online_rankings_server_test PRIVATE online_core)
add_test(NAME online_rankings_server COMMAND online_rankings_server_test)
add_executable(lobby_server_test tests/lobby_server_test.cpp)
target_include_directories(lobby_server_test PRIVATE tests)
target_link_libraries(lobby_server_test PRIVATE online_core)
add_test(NAME lobby_server COMMAND lobby_server_test)
add_executable(online_control_test tests/online_control_test.cpp)
target_include_directories(online_control_test PRIVATE tests)
target_link_libraries(online_control_test PRIVATE online_core)
add_test(NAME online_control COMMAND online_control_test)
add_executable(lobby_host_test tests/lobby_host_test.cpp)
target_include_directories(lobby_host_test PRIVATE tests)
target_link_libraries(lobby_host_test PRIVATE online_core)
add_test(NAME lobby_host COMMAND lobby_host_test)
add_executable(game_relay_test tests/game_relay_test.cpp)
target_link_libraries(game_relay_test PRIVATE online_core)
add_test(NAME game_relay COMMAND game_relay_test)
add_executable(lobby_server_main tools/lobby_server_main.cpp)
target_link_libraries(lobby_server_main PRIVATE online_core)
add_executable(online_room_test tests/online_room_test.cpp src/online_room.cpp)
target_include_directories(online_room_test PRIVATE src tests ${PS2_RUNTIME_DIR}/runtime/include)
target_link_libraries(online_room_test PRIVATE online_core)
add_test(NAME online_room COMMAND online_room_test)
add_executable(network_flow_test tests/network_flow_test.cpp src/network.cpp)
target_include_directories(network_flow_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
target_link_libraries(network_flow_test PRIVATE online_core)
add_test(NAME network_flow COMMAND network_flow_test)
add_executable(lobby_peer tools/lobby_peer.cpp)
target_include_directories(lobby_peer PRIVATE tests)
target_link_libraries(lobby_peer PRIVATE online_core)
add_executable(online_mock_server tools/online_mock_server.cpp)
target_link_libraries(online_mock_server PRIVATE online_core)

# The RE4 pack (packs/re4): Resident Evil 4's pieces as engine modules, reading what your own RE4 disc gives; no game's code.
# Its motion player's test needs your disc's motions: tools/guest/re4_motion_fixture.py RE4_ISO DIR, then -DRE4_FIXTURE=DIR
add_library(re4_pack STATIC packs/re4/re4_motion.cpp packs/re4/re4_motion_player.cpp packs/re4/re4_world.cpp packs/re4/re4_enemy.cpp packs/re4/re4_ganado.cpp packs/re4/re4_dog.cpp packs/re4/re4_crow.cpp packs/re4/re4_bat.cpp packs/re4/re4_snake.cpp packs/re4/re4_novistador.cpp packs/re4/re4_obj16.cpp packs/re4/re4_armadura.cpp packs/re4/re4_spider.cpp packs/re4/re4_cow.cpp packs/re4/re4_box.cpp packs/re4/re4_plaga.cpp packs/re4/re4_regenerador.cpp packs/re4/re4_thrown.cpp packs/re4/re4_effects.cpp)
target_include_directories(re4_pack PUBLIC packs/re4)
set(RE4_FIXTURE "" CACHE PATH "tools/guest/re4_motion_fixture.py's folder, for the RE4 pack's motion test")
add_executable(re4_motion_test packs/re4/tests/re4_motion_test.cpp)
target_link_libraries(re4_motion_test PRIVATE re4_pack)
# The Ganado's pieces that need no disc: its door and window geometry and the sequence keys it reads
add_executable(re4_ganado_test packs/re4/tests/re4_ganado_test.cpp)
target_link_libraries(re4_ganado_test PRIVATE re4_pack)
add_test(NAME re4_ganado COMMAND re4_ganado_test)
# an RE4 effect played offline into pictures, for checking it against RE4's (not a ctest: it needs the RE4 pack's effects folder)
add_executable(re4_effects_render packs/re4/tests/re4_effects_render.cpp)
target_link_libraries(re4_effects_render PRIVATE re4_pack)
if(RE4_FIXTURE)
    add_test(NAME re4_motion COMMAND re4_motion_test ${RE4_FIXTURE})
endif()

# The keyboard and mouse: the keys' modes and the pointer over the games' menus (src/controls.h, src/pointer.h, src/menus.h)
set(CONTROL_SOURCES src/controls.cpp src/menu_pictures.cpp src/pointer.cpp src/text_map.cpp src/menus.cpp src/menus_title.cpp src/menus_save.cpp src/menus_net.cpp src/menus_lobby.cpp src/menus_play.cpp src/menus_select.cpp src/menus_collection.cpp src/menus_keyboard.cpp)

# A game's recompiled code and the runtime: the runtime's VU1 translator reads the tables in the game's code (its
# vu1programs.cpp), so each needs the other. Apple's linker finds symbols in any order; GNU ld (MinGW) reads static libraries
# once, left to right, so there they are one group it reads until nothing new is found
macro(game_code_libraries variable code)
    if(APPLE)
        set(${variable} ${code} ps2runtime)
    else()
        set(${variable} "$<LINK_GROUP:RESCAN,${code},ps2runtime,ps2hw>")
    endif()
endmacro()
game_code_libraries(FILE1_CODE file1_code)
game_code_libraries(FILE2_CODE file2_code)

# Your own disc images (Japan), either or both: each game is its own program
set(FILE1_DISC "" CACHE FILEPATH "Your Biohazard Outbreak (Japan, SLPM-65428) disc image")
set(FILE2_DISC "" CACHE FILEPATH "Your Biohazard Outbreak File 2 (Japan, SLPM-65692) disc image")
if(NOT FILE1_DISC AND NOT FILE2_DISC)
    message(FATAL_ERROR "Set FILE1_DISC and/or FILE2_DISC to your disc images: cmake -DFILE2_DISC=/path/to/game.iso ...")
endif()

# Leon S. Kennedy as File 1's ninth character (src/leon.h). Out of the game for now: turn this on to bring him back. It is the one
# switch: File 1's hooks and the Studio's builds (tools/bh_studio.py reads it from build/CMakeCache.txt) both follow it
option(OO_LEON "Leon as File 1's ninth character" OFF)

# File 2's enemies in File 1 (src/transplant.h): with both discs, File 2's AI for the kinds File 1 has none of, carried into File 1's
# memory (tools/bh_transplant.py) and recompiled with File 1 as its generated overlay "transplant"
set(TRANSPLANT_KINDS 11 14 34 42 46 48 54 62)
if(FILE1_DISC AND FILE2_DISC)
    set(transplant ${CMAKE_CURRENT_BINARY_DIR}/transplant)
    file(GLOB transplant_tools ${CMAKE_CURRENT_SOURCE_DIR}/tools/*.py)
    add_custom_command(
        OUTPUT ${transplant}/transplant.bin ${transplant}/transplant.json ${transplant}/transplant_blob.c
        COMMAND ${CMAKE_COMMAND} -E env FILE1_DISC=${FILE1_DISC} FILE2_DISC=${FILE2_DISC} PS2_RUNTIME_DIR=${PS2_RUNTIME_DIR}
                ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_transplant.py build file2 file1 ${transplant} ${TRANSPLANT_KINDS}
        DEPENDS ${transplant_tools} ${CMAKE_CURRENT_SOURCE_DIR}/config/file1.toml ${CMAKE_CURRENT_SOURCE_DIR}/config/file2.toml
        COMMENT "Carrying File 2's enemy AI into File 1"
        VERBATIM)
    set(FILE1_GENERATED GENERATED ${transplant} GENERATED_DEPENDS ${transplant}/transplant.bin ${transplant}/transplant.json)
    set(FILE1_TRANSPLANT ${transplant}/transplant_blob.c)
endif()

# The games' own ported source (a private folder that is not part of this repository): functions of the games the decompilation
# has matched, which stand in for the recompiled ones. The folder's CMakeLists.txt sets DECOMP_FILE1_SOURCES and
# DECOMP_FILE2_SOURCES (each game's source files), DECOMP_INCLUDES, and DECOMP_FILE1_REPLACE and DECOMP_FILE2_REPLACE, the
# TOML files recomp.py's --replace reads. Without the folder the games are the recompiled code alone.
set(DECOMP_PORT_DIR "" CACHE PATH "The games' own ported source (private); empty for the recompiled code alone")
if(DECOMP_PORT_DIR)
    add_subdirectory(${DECOMP_PORT_DIR} decomp-port)
endif()

# The ported source is compiled by the rules the game's own compiler kept: the PS2's float instructions round each product and sum
# apart (no fused multiply-add), a signed number that overflows wraps, and memory is read through a pointer of another type
set(DECOMP_COMPILE_OPTIONS "-ffp-contract=off;-fwrapv;-fno-strict-aliasing")

if(FILE1_DISC)
    ps2_recompile(file1_code CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/config/file1.toml DISC ${FILE1_DISC} EXECUTABLE SLPM_654.28
                  FILES 64 ${FILE1_GENERATED} REPLACE ${DECOMP_FILE1_REPLACE})
    add_executable(biohazard-file1 src/file1.cpp ${CONTROL_SOURCES} src/tsnd.cpp src/network.cpp src/loadhigh.cpp src/usbsrch.cpp
                   src/avewrap.cpp src/lobbytrace.cpp src/typing.cpp ${PARTNER_AI_SOURCES} ${MODS_SOURCES} src/widescreen.cpp src/intro.cpp
                   src/transplant.cpp src/guest_weapons.cpp src/guest_weapons_file1.cpp src/re4_objects.cpp src/collision_ray.cpp src/re4_ceilings.cpp src/re4_doors.cpp src/re4_windows.cpp src/re4_racks.cpp src/re4_cranks.cpp src/re4_levers.cpp src/re4_floor_switches.cpp src/re4_effects_game.cpp src/re4_enemies.cpp src/re4_random_item.cpp src/re4_enemy_packs.cpp src/re4_pack.cpp src/re4_sound.cpp src/sixty_fps.cpp src/sixty_fps_blend.cpp ${FILE1_TRANSPLANT})
    if(FILE1_TRANSPLANT)
        target_compile_definitions(biohazard-file1 PRIVATE TRANSPLANT=1)
    endif()
    # Leon as File 1's ninth character (src/leon.h)
    target_compile_definitions(biohazard-file1 PRIVATE OO_LEON=$<BOOL:${OO_LEON}>)
    if(OO_LEON)
        target_sources(biohazard-file1 PRIVATE src/leon.cpp)
    endif()
    target_link_libraries(biohazard-file1 PRIVATE ${FILE1_CODE} re4_pack online_core)
    if(DECOMP_FILE1_SOURCES)
        target_sources(biohazard-file1 PRIVATE ${DECOMP_FILE1_SOURCES})
        target_include_directories(biohazard-file1 PRIVATE ${DECOMP_INCLUDES})
        set_source_files_properties(${DECOMP_FILE1_SOURCES} PROPERTIES COMPILE_OPTIONS "${DECOMP_COMPILE_OPTIONS}")
    endif()
endif()

if(FILE2_DISC)
    ps2_recompile(file2_code CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/config/file2.toml DISC ${FILE2_DISC} EXECUTABLE SLPM_656.92
                  FILES 64 REPLACE ${DECOMP_FILE2_REPLACE})
    set(FILE2_SOURCES ${CONTROL_SOURCES} src/tsnd.cpp src/network.cpp src/loadhigh.cpp src/usbsrch.cpp src/avewrap.cpp src/lobbytrace.cpp src/typing.cpp
                      ${PARTNER_AI_SOURCES} ${MODS_SOURCES} src/widescreen.cpp src/intro.cpp src/guest_weapons.cpp
                      src/guest_weapons_file2.cpp src/re4_file2_absent.cpp src/sixty_fps.cpp src/sixty_fps_blend.cpp src/file3.cpp src/file3_hooks.cpp src/file3_select.cpp src/file3_rules.cpp src/file3_title.cpp src/ui_kit.cpp)
    add_executable(biohazard-file2 src/file2.cpp ${FILE2_SOURCES})
    target_link_libraries(biohazard-file2 PRIVATE ${FILE2_CODE} online_core)
    # File 3 (docs/file3-architecture.md): File 2's program with File 1's scenarios laid into File 2's disc; it needs both discs
    if(FILE1_DISC)
        set(file3_registry ${CMAKE_CURRENT_BINARY_DIR}/file3_registry.h)
        add_custom_command(
            OUTPUT ${file3_registry}
            COMMAND ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_file3_registry.py header ${file3_registry}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_file3_registry.py ${CMAKE_CURRENT_SOURCE_DIR}/config/file3.toml
            COMMENT "Writing File 3's registry"
            VERBATIM)
        # every scenario's rooms, read from the two discs
        set(file3_rooms ${CMAKE_CURRENT_BINARY_DIR}/file3_rooms.h)
        add_custom_command(
            OUTPUT ${file3_rooms}
            COMMAND ${CMAKE_COMMAND} -E env FILE1_DISC=${FILE1_DISC} FILE2_DISC=${FILE2_DISC}
                    ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_file3_registry.py rooms ${file3_rooms}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_file3_registry.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_archive.py ${CMAKE_CURRENT_SOURCE_DIR}/config/file3.toml
            COMMENT "Listing File 3's rooms"
            VERBATIM)
        # File 1's AI for the enemy kinds File 2 has none of, carried into File 2's memory (tools/bh_transplant.py build file1 file2) and recompiled as
        # the generated overlay "transplant" of a second copy of File 2's code, the one File 3 uses
        execute_process(COMMAND ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_file3_registry.py carried
                        OUTPUT_VARIABLE FILE3_CARRIED_KINDS OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        separate_arguments(FILE3_CARRIED_KINDS)
        set(file1ai ${CMAKE_CURRENT_BINARY_DIR}/file1ai)
        file(GLOB file3_transplant_tools ${CMAKE_CURRENT_SOURCE_DIR}/tools/*.py)
        add_custom_command(
            OUTPUT ${file1ai}/transplant.bin ${file1ai}/transplant.json ${file1ai}/transplant_blob.c
            COMMAND ${CMAKE_COMMAND} -E env FILE1_DISC=${FILE1_DISC} FILE2_DISC=${FILE2_DISC} PS2_RUNTIME_DIR=${PS2_RUNTIME_DIR}
                    ${PS2_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bh_transplant.py build file1 file2 ${file1ai} ${FILE3_CARRIED_KINDS}
            DEPENDS ${file3_transplant_tools} ${CMAKE_CURRENT_SOURCE_DIR}/config/file1.toml ${CMAKE_CURRENT_SOURCE_DIR}/config/file2.toml ${CMAKE_CURRENT_SOURCE_DIR}/config/file3.toml
            COMMENT "Carrying File 1's enemy AI into File 2"
            VERBATIM)
        ps2_recompile(file3_code CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/config/file2.toml DISC ${FILE2_DISC} EXECUTABLE SLPM_656.92
                      FILES 64 GENERATED ${file1ai} GENERATED_DEPENDS ${file1ai}/transplant.bin ${file1ai}/transplant.json REPLACE ${DECOMP_FILE2_REPLACE})
        game_code_libraries(FILE3_CODE file3_code)
        add_executable(biohazard-file3 src/file2.cpp ${FILE2_SOURCES} ${file3_registry} ${file3_rooms} ${file1ai}/transplant_blob.c)
        set_source_files_properties(${file1ai}/transplant_blob.c PROPERTIES GENERATED TRUE)
        target_compile_definitions(biohazard-file3 PRIVATE FILE3=1 FILE3_CARRIED=1)
        target_include_directories(biohazard-file3 PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
        target_link_libraries(biohazard-file3 PRIVATE ${FILE3_CODE} online_core)
        # The games' own ported source stands in for File 3's recompiled functions too (File 3 is File 2's program)
        if(DECOMP_FILE2_SOURCES)
            target_sources(biohazard-file3 PRIVATE ${DECOMP_FILE2_SOURCES})
            target_include_directories(biohazard-file3 PRIVATE ${DECOMP_INCLUDES})
        endif()
        # The registry's lookups (no disc needed to run it)
        add_executable(file3_registry_test tests/file3_registry_test.cpp src/file3.cpp ${file3_registry} ${file3_rooms})
        target_include_directories(file3_registry_test PRIVATE src ${CMAKE_CURRENT_BINARY_DIR} ${PS2_RUNTIME_DIR}/runtime/include)
        add_test(NAME file3_registry COMMAND file3_registry_test)
        # File 3's UI elements (no disc needed)
        add_executable(ui_kit_test tests/ui_kit_test.cpp src/ui_kit.cpp)
        target_include_directories(ui_kit_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
        add_test(NAME ui_kit COMMAND ui_kit_test)
    endif()
    if(DECOMP_FILE2_SOURCES)
        target_sources(biohazard-file2 PRIVATE ${DECOMP_FILE2_SOURCES})
        target_include_directories(biohazard-file2 PRIVATE ${DECOMP_INCLUDES})
        # The PS2's float instructions round each product and sum apart: no fused multiply-add in the ported source
        set_source_files_properties(${DECOMP_FILE2_SOURCES} PROPERTIES COMPILE_OPTIONS "${DECOMP_COMPILE_OPTIONS}")
    endif()
endif()

# The playthrough test's and the release script's own checks (no game, no disc, nothing built)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME playtest_tools COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_playtest.py)
    add_test(NAME make_release_tools COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_make_release.py)
    # The picture comparison (tools/picture_diff.py) on pictures the test makes
    add_test(NAME picture_diff_tool COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_picture_diff.py)
    set_tests_properties(playtest_tools make_release_tools picture_diff_tool PROPERTIES TIMEOUT 300)
    # (skipped when the Python CMake found has no Pillow or NumPy)
    set_tests_properties(picture_diff_tool PROPERTIES SKIP_RETURN_CODE 77)
endif()

# The Controls tab's default keys, read from each built game (needs the discs: skipped without them)
if(FILE1_DISC OR FILE2_DISC)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME controls_check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/controls_check.py --build ${CMAKE_BINARY_DIR})
        set_tests_properties(controls_check PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        if(NOT WIN32)
            # Every label and description of the settings screens, drawn by ui_preview on each game's rows, fits its place
            add_test(NAME ui_text_check COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/ui_text_check.py --build ${CMAKE_BINARY_DIR})
            set_tests_properties(ui_text_check PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
        endif()
    endif()
endif()

# Windows: each game's manifest (UTF-8 paths, long paths, DPI) and SDL3.dll beside it (the runtime's ps2_windows_program;
# nothing on other systems). Its SDL3.dll step names SDL3::SDL3, which find_package makes visible only in the folder that
# found it: found here too
if(WIN32)
    find_package(SDL3 REQUIRED CONFIG)
endif()
foreach(game biohazard-file1 biohazard-file2 biohazard-file3)
    if(TARGET ${game})
        ps2_windows_program(${game})
    endif()
endforeach()

# The launcher (launcher-qt/: the install wizard and the launcher window, Qt 6). Off by default, so the games build without
# Qt; it also builds on its own (docs/launcher.md)
option(BH_BUILD_LAUNCHER "Build the Qt launcher (launcher-qt/) with the games" OFF)
if(BH_BUILD_LAUNCHER)
    add_subdirectory(launcher-qt)
endif()
