cmake_minimum_required(VERSION 3.20)
project(biohazard_outbreak_mac VERSION 0.3.0 LANGUAGES C CXX)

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
set(MODS_SOURCES src/mods.cpp src/mod_settings.cpp src/packs.cpp src/language.cpp src/native_settings.cpp src/rules.cpp src/saves.cpp src/stats.cpp src/report.cpp src/run_timer.cpp src/controller.cpp src/hud.cpp src/hud_layout.cpp src/perf_counter.cpp src/game_pad.cpp src/cheats.cpp src/first_person.cpp src/modern_camera.cpp src/modern_camera_config.cpp src/modern_camera_game.cpp src/restroom_mirrors.cpp src/sound_mix.cpp src/narrator.cpp src/audio_cues.cpp src/jukebox.cpp src/first_person_aim.cpp src/rules_hooks.cpp src/classic_controls.cpp src/comfort.cpp src/comfort_readout.cpp src/comfort_pause.cpp src/comfort_skip.cpp src/comfort_remember.cpp src/comfort_unlock.cpp src/comfort_quickturn.cpp src/comfort_door.cpp src/comfort_enemies.cpp src/comfort_fast.cpp src/comfort_recording.cpp src/comfort_screenshot.cpp src/comfort_bindings.cpp src/comfort_subtitle.cpp src/native_online.cpp src/online_preview.cpp src/hints.cpp src/rule_sets.cpp src/whats_new.cpp src/comfort_world.cpp src/comfort_aim.cpp src/comfort_partners.cpp src/comfort_rooms.cpp src/saving_time.cpp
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
# The sound levels' gains (no disc needed)
add_executable(sound_mix_test tests/sound_mix_test.cpp)
target_include_directories(sound_mix_test PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
add_test(NAME sound_mix COMMAND sound_mix_test)
add_executable(adaptive_vsync_test tests/adaptive_vsync_test.cpp)
target_include_directories(adaptive_vsync_test PRIVATE ps2-native-runtime/runtime/src)
add_test(NAME adaptive_vsync COMMAND adaptive_vsync_test)
# A ray against a room's collision triangles (no disc needed: the bar's own triangles are in the test)
add_executable(collision_ray_test tests/collision_ray_test.cpp src/collision_ray.cpp)
target_include_directories(collision_ray_test PRIVATE src)
add_test(NAME collision_ray COMMAND collision_ray_test)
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
    add_executable(ui_preview tests/ui_preview.cpp src/native_settings.cpp src/mod_settings.cpp)
    target_include_directories(ui_preview PRIVATE src ${PS2_RUNTIME_DIR}/runtime/include)
endif()

# The online room directory (src/online_protocol.h): its messages, sockets, server and client, and the mock server the Online screens are tried against
add_library(online_core STATIC src/online_protocol.cpp src/online_socket.cpp src/online_server.cpp src/online_client.cpp src/online_session.cpp src/online_lan.cpp src/online_upnp.cpp src/online_code.cpp src/online_rankings.cpp src/lobby_wire.cpp src/lobby_server.cpp src/game_relay.cpp)
target_include_directories(online_core PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(online_core PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(online_core PUBLIC ws2_32)
endif()
add_executable(online_protocol_test tests/online_protocol_test.cpp)
target_link_libraries(online_protocol_test PRIVATE online_core)
add_test(NAME online_protocol COMMAND online_protocol_test)
add_executable(online_directory_test tests/online_directory_test.cpp)
target_link_libraries(online_directory_test PRIVATE online_core)
add_test(NAME online_directory COMMAND online_directory_test)
# (the session test makes a temporary folder with mkdtemp: not built for Windows)
if(NOT WIN32)
    add_executable(online_session_test tests/online_session_test.cpp)
    target_link_libraries(online_session_test PRIVATE online_core)
    add_test(NAME online_session COMMAND online_session_test)
endif()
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
target_link_libraries(lobby_server_test PRIVATE online_core)
add_test(NAME lobby_server COMMAND lobby_server_test)
add_executable(game_relay_test tests/game_relay_test.cpp)
target_link_libraries(game_relay_test PRIVATE online_core)
add_test(NAME game_relay COMMAND game_relay_test)
add_executable(lobby_server_main tools/lobby_server_main.cpp)
target_link_libraries(lobby_server_main PRIVATE online_core)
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
set(CONTROL_SOURCES src/controls.cpp src/pointer.cpp src/text_map.cpp src/menus.cpp src/menus_title.cpp src/menus_save.cpp src/menus_net.cpp src/menus_lobby.cpp src/menus_play.cpp src/menus_select.cpp src/menus_collection.cpp src/menus_keyboard.cpp)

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

if(FILE1_DISC)
    ps2_recompile(file1_code CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/config/file1.toml DISC ${FILE1_DISC} EXECUTABLE SLPM_654.28
                  FILES 64 ${FILE1_GENERATED} REPLACE ${DECOMP_FILE1_REPLACE})
    add_executable(biohazard-file1 src/file1.cpp ${CONTROL_SOURCES} src/tsnd.cpp src/network.cpp src/loadhigh.cpp src/usbsrch.cpp
                   src/avewrap.cpp src/lobbytrace.cpp src/typing.cpp ${PARTNER_AI_SOURCES} ${MODS_SOURCES} src/widescreen.cpp src/intro.cpp
                   src/transplant.cpp src/guest_weapons.cpp src/guest_weapons_file1.cpp src/leon.cpp src/re4_objects.cpp src/collision_ray.cpp src/re4_ceilings.cpp src/re4_doors.cpp src/re4_windows.cpp src/re4_racks.cpp src/re4_cranks.cpp src/re4_levers.cpp src/re4_floor_switches.cpp src/re4_effects_game.cpp src/re4_enemies.cpp src/re4_random_item.cpp src/re4_enemy_packs.cpp src/re4_pack.cpp src/re4_sound.cpp src/sixty_fps.cpp src/sixty_fps_blend.cpp ${FILE1_TRANSPLANT})
    if(FILE1_TRANSPLANT)
        target_compile_definitions(biohazard-file1 PRIVATE TRANSPLANT=1)
    endif()
    target_link_libraries(biohazard-file1 PRIVATE ${FILE1_CODE} re4_pack online_core)
    if(DECOMP_FILE1_SOURCES)
        target_sources(biohazard-file1 PRIVATE ${DECOMP_FILE1_SOURCES})
        target_include_directories(biohazard-file1 PRIVATE ${DECOMP_INCLUDES})
        # The PS2's float instructions round each product and sum apart: no fused multiply-add in the ported source
        set_source_files_properties(${DECOMP_FILE1_SOURCES} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
    endif()
endif()

if(FILE2_DISC)
    ps2_recompile(file2_code CONFIG ${CMAKE_CURRENT_SOURCE_DIR}/config/file2.toml DISC ${FILE2_DISC} EXECUTABLE SLPM_656.92
                  FILES 64 REPLACE ${DECOMP_FILE2_REPLACE})
    add_executable(biohazard-file2 src/file2.cpp ${CONTROL_SOURCES} src/tsnd.cpp src/network.cpp src/loadhigh.cpp src/usbsrch.cpp src/avewrap.cpp src/lobbytrace.cpp src/typing.cpp
                   ${PARTNER_AI_SOURCES} ${MODS_SOURCES} src/widescreen.cpp src/intro.cpp src/guest_weapons.cpp
                   src/guest_weapons_file2.cpp src/re4_file2_absent.cpp src/sixty_fps.cpp src/sixty_fps_blend.cpp)
    target_link_libraries(biohazard-file2 PRIVATE ${FILE2_CODE} online_core)
    if(DECOMP_FILE2_SOURCES)
        target_sources(biohazard-file2 PRIVATE ${DECOMP_FILE2_SOURCES})
        target_include_directories(biohazard-file2 PRIVATE ${DECOMP_INCLUDES})
        # The PS2's float instructions round each product and sum apart: no fused multiply-add in the ported source
        set_source_files_properties(${DECOMP_FILE2_SOURCES} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
    endif()
endif()

# Windows: each game's manifest (UTF-8 paths, long paths, DPI) and SDL3.dll beside it (the runtime's ps2_windows_program;
# nothing on other systems). Its SDL3.dll step names SDL3::SDL3, which find_package makes visible only in the folder that
# found it: found here too
if(WIN32)
    find_package(SDL3 REQUIRED CONFIG)
endif()
foreach(game biohazard-file1 biohazard-file2)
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
