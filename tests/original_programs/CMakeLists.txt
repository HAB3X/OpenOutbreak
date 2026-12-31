# The game's graphics programs as a yardstick: their own code from the disc, run by the old port's vector processor. tools/meshes.py builds
# and runs it; nothing here is part of the port.
cmake_minimum_required(VERSION 3.20)
project(original_programs CXX)
set(CMAKE_CXX_STANDARD 20)
set(OLD_PORT "" CACHE PATH "The old port's folder")
set(HARDWARE ${OLD_PORT}/ps2-native-runtime/hw)
file(GLOB CHIP ${HARDWARE}/gs/*.cpp)
add_executable(original_programs main.cpp ${HARDWARE}/ee/vu.cpp ${HARDWARE}/ee/vif.cpp ${HARDWARE}/ee/gif.cpp ${CHIP})
target_include_directories(original_programs PRIVATE ${HARDWARE} ${OLD_PORT}/ps2-native-runtime)
