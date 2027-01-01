cmake_minimum_required(VERSION 3.25)
project(openoutbreak_launcher VERSION 0.5.2 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

find_package(Qt6 6.10 REQUIRED COMPONENTS CorePrivate Gui Quick Test)
find_package(SDL3 REQUIRED)
qt_standard_project_setup(REQUIRES 6.10)
set(port ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(stage beta)                                     # behind the version, while there is one: beta, beta2 or nothing. tools/downloads.py reads it here too
option(LAUNCHER_TEST_UPDATES "For tests: ask a stand-in on this computer for updates. Never for players" OFF)

# The film decoder is the game's own, compiled once more for the launcher
add_library(film_decoder STATIC ${port}/platform/movie_file.c ${port}/platform/mpeg_blocks.c ${port}/platform/mpeg_codes.c
            ${port}/platform/mpeg_motion.c ${port}/platform/mpeg_pieces.c ${port}/platform/mpeg_video.c)
target_include_directories(film_decoder PUBLIC ${port}/platform PRIVATE ${port}/runtime)
target_compile_options(film_decoder PRIVATE -O2)

# What works without a window; the tests use it too
# How texture packs name their pictures, and how these are packed: the game's own code too
add_library(pack_pictures STATIC ${port}/drawing/decode.c ${port}/drawing/pack_picture.c ${port}/drawing/packed_picture.c ${port}/drawing/smaller_copies.c ${port}/drawing/texture_name.c)
target_compile_options(pack_pictures PRIVATE -O2)

# The game's own encrypted lines
add_library(web_lines STATIC ${port}/network/certificate_key.c ${port}/network/lines.c ${port}/network/secure_line.c ${port}/network/secure_line_linux.c ${port}/network/secure_line_mac.c
            ${port}/network/secure_line_windows.c ${port}/network/sockets.c)
if(WIN32)
    target_link_libraries(web_lines PRIVATE ws2_32 secur32 crypt32)
elseif(APPLE)
    target_link_libraries(web_lines PRIVATE "-framework Security" "-framework CoreFoundation")
else()
    target_compile_definitions(web_lines PRIVATE _GNU_SOURCE)
    target_link_libraries(web_lines PRIVATE dl)
endif()

add_library(launcher_core STATIC src/archive.cpp src/artwork.cpp src/card_image.cpp src/dates.cpp src/disc_check.cpp src/disc_check.h src/disc_contents.cpp src/disc_image.cpp src/finder.cpp src/finder.h
            src/game_settings.cpp src/game_run.cpp src/game_run.h src/installed.cpp src/known_disc.cpp src/mod_adder.cpp src/mod_adder.h src/model_check.cpp src/mods.cpp src/profiles.cpp src/release.cpp src/save_check.cpp src/saves.cpp src/shortcut.cpp src/start_options.cpp src/web.cpp)
if(WIN32)
    target_link_libraries(launcher_core PRIVATE ole32 uuid)        # shortcuts
endif()
target_include_directories(launcher_core PUBLIC src)
target_link_libraries(launcher_core PUBLIC Qt6::Core PRIVATE Qt6::CorePrivate Qt6::Gui pack_pictures web_lines)
target_compile_definitions(launcher_core PUBLIC LAUNCHER_TEST_UPDATES=$<BOOL:${LAUNCHER_TEST_UPDATES}>)
target_compile_options(launcher_core PUBLIC -Wall -Wextra -Wshadow)
qt_add_resources(launcher_core discs PREFIX /discs BASE discs FILES discs/SLPM-65428.tsv discs/SLPM-65692.tsv)

qt_add_executable(outbreak-launcher src/main.cpp src/events.cpp src/events.h)
option(LAUNCHER_MODS "Texture packs: a page for them, and dropping them on the window" ON)
target_compile_definitions(outbreak-launcher PRIVATE LAUNCHER_VERSION="${PROJECT_VERSION}" LAUNCHER_STAGE="${stage}" LAUNCHER_MODS=$<BOOL:${LAUNCHER_MODS}>)
if(NOT APPLE)                                       # on a Mac the app around it has the name a player sees
    set_target_properties(outbreak-launcher PROPERTIES OUTPUT_NAME OpenOutbreak WIN32_EXECUTABLE ON
                          RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/program)          # Qt makes a folder OpenOutbreak beside it
endif()
if(WIN32)                                           # its picture and version, as Windows shows them; tools/launcher.py makes the picture
    configure_file(windows.rc.in windows.rc @ONLY)
    target_sources(outbreak-launcher PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/windows.rc)
endif()
file(GLOB screens RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/*.qml)
foreach(screen ${screens})
    get_filename_component(name ${screen} NAME)
    set_source_files_properties(${screen} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(qml/App.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(outbreak-launcher URI OpenOutbreak VERSION 1.0 QML_FILES ${screens}
                  SOURCES src/art.cpp src/art.h src/backdrop.cpp src/backdrop.h src/city.cpp src/city.h src/device.cpp src/device.h src/file_window.cpp src/file_window.h src/film.cpp src/film.h src/launcher.cpp src/launcher.h
                          src/reading.cpp src/reading.h src/ring.cpp src/ring.h src/updater.cpp src/updater.h)
target_include_directories(outbreak-launcher PRIVATE src)
qt_add_resources(outbreak-launcher fonts PREFIX /fonts BASE fonts FILES fonts/ArchivoNarrow-Variable.ttf fonts/BarlowCondensed-Bold.ttf
                 fonts/OFL-ArchivoNarrow.txt fonts/OFL-Barlow.txt)
target_link_libraries(outbreak-launcher PRIVATE launcher_core film_decoder Qt6::Quick SDL3::SDL3)

add_executable(swap swap/swap.c)                    # puts a new version in the place of this one
set_target_properties(swap PROPERTIES WIN32_EXECUTABLE ON)
if(NOT APPLE)
    set_target_properties(swap PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/program)
endif()

enable_testing()
qt_add_executable(launcher_test tests/launcher_test.cpp)
target_link_libraries(launcher_test PRIVATE launcher_core Qt6::Test)
add_test(NAME launcher_test COMMAND launcher_test)
qt_add_executable(make_cards tests/make_cards.cpp)
target_link_libraries(make_cards PRIVATE launcher_core)
qt_add_executable(make_mods tests/make_mods.cpp)
target_link_libraries(make_mods PRIVATE launcher_core pack_pictures Qt6::Gui)
qt_add_executable(make_icon tools/make_icon.cpp)
target_link_libraries(make_icon PRIVATE Qt6::Gui)
qt_add_executable(make_discs tests/make_discs.cpp)
target_link_libraries(make_discs PRIVATE Qt6::Core)
