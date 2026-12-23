# The launcher: the install wizard and the launcher window, in Qt 6 Widgets, for macOS, Windows and Linux (docs/launcher.md).
# Its own project, so the games build without Qt; the top-level CMakeLists.txt adds it with -DBH_BUILD_LAUNCHER=ON.
cmake_minimum_required(VERSION 3.21)
project(biohazard_launcher VERSION 0.3.0 LANGUAGES CXX)
# A "-test1" after the numbers marks a test build (src/update.cpp); a CMake version cannot carry it
set(BH_VERSION_SUFFIX "-test1")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
find_package(Qt6 6.5 QUIET COMPONENTS Test)

# Everything but main(): the program and the tests link it
add_library(launcher_core STATIC
    src/cardimport.cpp
    src/disc.cpp
    src/games.cpp
    src/keynames.cpp
    src/launcherwindow.cpp
    src/layout.cpp
    src/programs.cpp
    src/starter.cpp
    src/store.cpp
    src/update.cpp
    src/windowless.cpp
    src/wizard.cpp)
target_include_directories(launcher_core PUBLIC src)
target_link_libraries(launcher_core PUBLIC Qt6::Widgets)
# The version the update check compares releases with
target_compile_definitions(launcher_core PUBLIC BH_LAUNCHER_VERSION="${PROJECT_VERSION}${BH_VERSION_SUFFIX}")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(launcher_core PRIVATE -Wall -Wextra)
endif()

# WIN32: a Windows GUI program (no console window of its own)
add_executable(biohazard-launcher WIN32 src/main.cpp)
target_link_libraries(biohazard-launcher PRIVATE launcher_core)

if(TARGET Qt6::Test)
    enable_testing()
    add_executable(launcher_test tests/launcher_test.cpp)
    target_link_libraries(launcher_test PRIVATE launcher_core Qt6::Test)
    add_test(NAME launcher_test COMMAND launcher_test)
endif()
