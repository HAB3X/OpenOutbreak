cmake_minimum_required(VERSION 3.20)
project(ps2_native_runtime C CXX)
# Metal and its Objective-C++ are Apple's; elsewhere OpenGL draws (docs/windows.md)
if(APPLE)
    enable_language(OBJCXX)
elseif(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

# SDL3 from its install prefix (CMAKE_PREFIX_PATH or SDL3_DIR). Python runs the recompiler (recomp/*.py) and the disc tool
# at build time: a host program, the build machine's own even when cross-compiling (the toolchain's
# CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER), or PS2_PYTHON's
find_package(SDL3 REQUIRED CONFIG)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# Flags only clang knows (gcc, MinGW's compiler, has no float-cast-overflow option: its casts are the processor's anyway)
set(PS2_CLANG_ONLY $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-fno-strict-float-cast-overflow>)

set(PS2_RUNTIME_ROOT ${CMAKE_CURRENT_SOURCE_DIR} CACHE INTERNAL "")
set(PS2_PYTHON ${Python3_EXECUTABLE} CACHE INTERNAL "")

# The Vulkan renderer (docs/vulkan.md), off by default: with it off nothing of Vulkan is built and the games draw as before.
# Only the Vulkan headers are needed to build it; the loader is opened at run time through SDL, so nothing links Vulkan and a
# machine without it runs the games on OpenGL
option(PS2_VULKAN "Build the Vulkan renderer (--gs vulkan)" OFF)

# The hardware layer (hw/README.md)
add_library(ps2hw STATIC
    hw/ee/gif.cpp
    hw/ee/vif.cpp
    hw/ee/vu.cpp
    hw/ee/vu1translate.cpp
    hw/gs/gs.cpp
    hw/gs/gsdraw.cpp
    hw/gs/gsmemory.cpp
    hw/gs/gsscale.cpp
    hw/gs/gswide.cpp
    hw/gs/workers.cpp
    hw/hw/bc7.cpp
    hw/hw/gl.cpp
    hw/hw/gldevice.cpp
    hw/hw/hwgs.cpp
    hw/hw/layouttables.cpp
    hw/hw/replace.cpp
    hw/png.cpp
)
if(APPLE)
    target_sources(ps2hw PRIVATE hw/hw/metaldevice.mm)
    set_source_files_properties(hw/hw/metaldevice.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(ps2hw PUBLIC "-framework Metal" "-framework Foundation")
else()
    target_sources(ps2hw PRIVATE hw/hw/nometal.cpp)
endif()
if(PS2_VULKAN)
    find_path(PS2_VULKAN_INCLUDE_DIR vulkan/vulkan.h HINTS ENV VULKAN_SDK PATH_SUFFIXES include)
    if(NOT PS2_VULKAN_INCLUDE_DIR)
        message(FATAL_ERROR "PS2_VULKAN is on but the Vulkan headers (vulkan/vulkan.h) weren't found: install them (libvulkan-dev, "
                            "the Vulkan SDK) or set VULKAN_SDK")
    endif()
    # The shader compiler and checker: each compute shader is compiled to SPIR-V by glslc, checked by spirv-val and embedded in the
    # library (cmake/embed_spirv.cmake), so a missing tool stops the configure and nothing is read from disk at run time
    find_program(PS2_GLSLC glslc HINTS ENV VULKAN_SDK PATH_SUFFIXES bin)
    find_program(PS2_SPIRV_VAL spirv-val HINTS ENV VULKAN_SDK PATH_SUFFIXES bin)
    message(STATUS "Vulkan: headers ${PS2_VULKAN_INCLUDE_DIR}, glslc ${PS2_GLSLC}, spirv-val ${PS2_SPIRV_VAL}")
    if(NOT PS2_GLSLC OR NOT PS2_SPIRV_VAL)
        message(FATAL_ERROR "PS2_VULKAN is on but glslc and spirv-val weren't both found (the Vulkan SDK or the shader tools' package; "
                            "VULKAN_SDK helps)")
    endif()
    set(PS2_VK_SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/hw/hw/shaders/vulkan)
    file(GLOB PS2_VK_SHADER_INCLUDES ${PS2_VK_SHADER_DIR}/*.glsl)
    set(PS2_VK_SPIRV "")
    # name, source file, the define that picks the variant (STORAGE: 0 colour as 32 bit, 1 colour as 16 bit, 2 depth; the draw's
    # BLEND and HAS_DEPTH, joined by ;; none: ""), and
    # the Vulkan version the SPIR-V is made for (default 1.3). The draw's fragment shader is made for 1.1: from 1.3 on a GLSL
    # discard becomes a "demote" (the invocation goes on as a helper), and the draw's discards must end the invocation
    macro(ps2_vulkan_shader name source)
        set(spv ${CMAKE_CURRENT_BINARY_DIR}/shaders/${name}.spv)
        set(defines "")
        if(${ARGC} GREATER 2 AND NOT "${ARGV2}" STREQUAL "")
            # (one define, or several joined by ;)
            string(REPLACE ";" ";-D" defines "-D${ARGV2}")
        endif()
        set(shaderEnv vulkan1.3)
        if(${ARGC} GREATER 3)
            set(shaderEnv ${ARGV3})
        endif()
        add_custom_command(OUTPUT ${spv}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/shaders
            COMMAND ${PS2_GLSLC} --target-env=${shaderEnv} -O -I ${PS2_VK_SHADER_DIR} ${defines} ${PS2_VK_SHADER_DIR}/${source} -o ${spv}
            COMMAND ${PS2_SPIRV_VAL} --target-env ${shaderEnv} ${spv}
            DEPENDS ${PS2_VK_SHADER_DIR}/${source} ${PS2_VK_SHADER_INCLUDES}
            COMMENT "Compiling and checking Vulkan shader ${name}"
            VERBATIM)
        list(APPEND PS2_VK_SPIRV "${name}=${spv}")
        list(APPEND PS2_VK_SPIRV_FILES ${spv})
    endmacro()
    ps2_vulkan_shader(memory_from_target_0 memory_from_target.comp STORAGE=0)
    ps2_vulkan_shader(memory_from_target_1 memory_from_target.comp STORAGE=1)
    ps2_vulkan_shader(memory_from_target_2 memory_from_target.comp STORAGE=2)
    ps2_vulkan_shader(target_from_memory_0 target_from_memory.comp STORAGE=0)
    ps2_vulkan_shader(target_from_memory_1 target_from_memory.comp STORAGE=1)
    ps2_vulkan_shader(target_from_memory_2 target_from_memory.comp STORAGE=2)
    ps2_vulkan_shader(merge_writes merge_writes.comp)
    ps2_vulkan_shader(decode_level decode_level.comp)
    ps2_vulkan_shader(upscale upscale.comp)
    ps2_vulkan_shader(mip_down mip_down.comp)
    ps2_vulkan_shader(merge_circuits merge_circuits.comp)
    ps2_vulkan_shader(draw_vert draw.vert)
    # One fragment shader for each blending path (vulkanblend.h; BLEND in draw.frag): 0 interlock, 1 feedback (storage), 2 copy, 3
    # attachment (with and without the depth target)
    ps2_vulkan_shader(draw_frag_interlock draw.frag "BLEND=0" vulkan1.1)
    ps2_vulkan_shader(draw_frag_storage draw.frag "BLEND=1" vulkan1.1)
    ps2_vulkan_shader(draw_frag_copy draw.frag "BLEND=2" vulkan1.1)
    ps2_vulkan_shader(draw_frag_attach draw.frag "BLEND=3;HAS_DEPTH=0" vulkan1.1)
    ps2_vulkan_shader(draw_frag_attach_depth draw.frag "BLEND=3;HAS_DEPTH=1" vulkan1.1)
    # The window's drawing (step V4): the picture's three programs and SMAA's three passes, and the PC menus' overlay
    ps2_vulkan_shader(present_vert present.vert)
    ps2_vulkan_shader(present_frag present.frag)
    ps2_vulkan_shader(present_fxaa_frag present_fxaa.frag)
    ps2_vulkan_shader(present_crt_frag present_crt.frag)
    ps2_vulkan_shader(smaa_edges_frag smaa_edges.frag)
    ps2_vulkan_shader(smaa_weights_frag smaa_weights.frag)
    ps2_vulkan_shader(smaa_blend_frag smaa_blend.frag)
    ps2_vulkan_shader(overlay_vert overlay.vert)
    ps2_vulkan_shader(overlay_frag overlay.frag)
    string(REPLACE ";" "|" PS2_VK_SPIRV_ARGUMENT "${PS2_VK_SPIRV}")
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/vulkanshaders.cpp
        COMMAND ${CMAKE_COMMAND} -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/vulkanshaders.cpp "-DSHADERS=${PS2_VK_SPIRV_ARGUMENT}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_spirv.cmake
        DEPENDS ${PS2_VK_SPIRV_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_spirv.cmake
        COMMENT "Embedding the Vulkan shaders"
        VERBATIM)
    target_sources(ps2hw PRIVATE hw/hw/vulkangpu.cpp hw/hw/vulkanresources.cpp hw/hw/vulkandevice.cpp hw/hw/vulkanmemory.cpp hw/hw/vulkantexture.cpp hw/hw/vulkandraw.cpp hw/hw/vulkanbarriers.cpp
                                 hw/hw/vulkanblend.cpp hw/hw/vulkanalloc.cpp ${CMAKE_CURRENT_BINARY_DIR}/vulkanshaders.cpp)
    target_include_directories(ps2hw PUBLIC ${PS2_VULKAN_INCLUDE_DIR})
else()
    target_sources(ps2hw PRIVATE hw/hw/novulkan.cpp)
endif()
target_include_directories(ps2hw PUBLIC hw)
target_link_libraries(ps2hw PUBLIC SDL3::SDL3)
target_compile_options(ps2hw PRIVATE -O2 ${PS2_CLANG_ONLY} -Wno-deprecated-declarations)

# The runtime: memory, the kernel, the hardware registers, the DMAC, the IOP and the presenter
add_library(ps2runtime STATIC
    runtime/src/boot.cpp
    runtime/src/cpu.cpp
    runtime/src/disc.cpp
    runtime/src/display.cpp
    runtime/src/presentgl.cpp
    runtime/src/presentnull.cpp
    runtime/src/dmac.cpp
    runtime/src/gs.cpp
    runtime/src/replay.cpp
    runtime/src/gsrecord.cpp
    runtime/src/input.cpp
    runtime/src/control.cpp
    runtime/src/io.cpp
    runtime/src/kernel.cpp
    runtime/src/log.cpp
    runtime/src/memory.cpp
    runtime/src/render.cpp
    runtime/src/vu1record.cpp
    runtime/src/mmi.c
    runtime/src/iop/dbcman.cpp
    runtime/src/iop/dnas.cpp
    runtime/src/iop/ds2.cpp
    runtime/src/iop/mc2.cpp
    runtime/src/ipu/bitstream.cpp
    runtime/src/ipu/colour.cpp
    runtime/src/ipu/ipu.cpp
    runtime/src/ipu/mpeg.cpp
    runtime/src/ipu/vlc.cpp
    runtime/src/iop/sif.cpp
    runtime/src/iop/avetcp.cpp
    runtime/src/iop/avetcp_dns.cpp
    runtime/src/iop/avetcp_socket.cpp
    runtime/src/iop/cri_adx.cpp
    runtime/src/iop/cri_psm.cpp
    runtime/src/iop/cri_sj.cpp
    runtime/src/iop/hsyn.cpp
    runtime/src/iop/hsyn_voice.cpp
    runtime/src/iop/mcserv.cpp
    runtime/src/iop/netcnf.cpp
    runtime/src/iop/padman.cpp
    runtime/src/iop/servers.cpp
    runtime/src/iop/usbkb.cpp
    runtime/src/sound/libsd.cpp
    runtime/src/sound/output.cpp
    runtime/src/sound/spu2.cpp
    runtime/src/ui/menus.cpp
    runtime/src/ui/menuview.cpp
    runtime/src/ui/menutheme.cpp
    runtime/src/ui/mouseart.cpp
    runtime/src/ui/overlay.cpp
    runtime/src/ui/overlaygl.cpp
    runtime/src/ui/overlayrender.cpp
)
# The PC menus' fonts are built into the program (runtime/fonts)
set(ps2_fonts ${CMAKE_CURRENT_SOURCE_DIR}/runtime/fonts)
set_source_files_properties(runtime/src/ui/overlay.cpp PROPERTIES
    COMPILE_DEFINITIONS "PS2_FONTS_DIR=\"${ps2_fonts}\""
    OBJECT_DEPENDS "${ps2_fonts}/LuckiestGuy-Regular.ttf;${ps2_fonts}/Fredoka-SemiBold.ttf;${ps2_fonts}/Fredoka-Bold.ttf")
# The window drawn by Vulkan (step V4), where the Vulkan renderer is built; else a presenter that isn't there
if(PS2_VULKAN)
    target_sources(ps2runtime PRIVATE runtime/src/presentvk.cpp runtime/src/ui/overlayvk.cpp)
else()
    target_sources(ps2runtime PRIVATE runtime/src/presentnovulkan.cpp)
endif()
# What differs between the hosts: platform.h's interface, one file for each
if(WIN32)
    target_sources(ps2runtime PRIVATE runtime/src/platform_win32.cpp runtime/src/iop/hostnet_win32.cpp
                   runtime/src/presentnometal.cpp runtime/src/speech_none.cpp)
    # Winsock (AVE-TCP's sockets), the adapters' addresses (the default route's interface)
    target_link_libraries(ps2runtime PUBLIC ws2_32 iphlpapi avrt)
    # The C library's localtime_r and gmtime_r (MinGW's time.h has them behind this)
    target_compile_definitions(ps2runtime PRIVATE _POSIX_THREAD_SAFE_FUNCTIONS NOMINMAX)
    # MinGW's own libraries (libstdc++, libgcc, winpthread) linked in, so a program needs only SDL3.dll beside it
    if(MINGW)
        target_link_options(ps2runtime PUBLIC -static)
    endif()
elseif(APPLE)
    target_sources(ps2runtime PRIVATE runtime/src/platform_posix.cpp runtime/src/platform_mac.cpp runtime/src/iop/hostnet_posix.cpp
                   runtime/src/iop/hostnet_mac.cpp runtime/src/presentmetal.mm runtime/src/ui/overlaymetal.mm runtime/src/speech_mac.mm)
    set_source_files_properties(runtime/src/presentmetal.mm runtime/src/ui/overlaymetal.mm runtime/src/speech_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(ps2runtime PUBLIC resolv "-framework QuartzCore" "-framework AVFoundation")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # (docs/linux.md) OpenGL is loaded through SDL (SDL_GL_GetProcAddress), so nothing links libGL
    find_package(Threads REQUIRED)
    target_sources(ps2runtime PRIVATE runtime/src/platform_posix.cpp runtime/src/platform_linux.cpp runtime/src/iop/hostnet_posix.cpp
                   runtime/src/iop/hostnet_linux.cpp runtime/src/presentnometal.cpp runtime/src/speech_none.cpp)
    target_link_libraries(ps2runtime PUBLIC Threads::Threads resolv ${CMAKE_DL_LIBS})
    # The program's own functions in its dynamic symbol table, so a crash's call stack (backtrace_symbols) names them: the
    # recompiled functions' names are their guest addresses (log.cpp's Backtrace)
    target_link_options(ps2runtime PUBLIC -rdynamic)
else()
    message(FATAL_ERROR "ps2-native-runtime builds for macOS, Windows and Linux")
endif()
target_include_directories(ps2runtime PUBLIC runtime/include PRIVATE runtime/src)
target_link_libraries(ps2runtime PUBLIC ps2hw SDL3::SDL3)
target_compile_options(ps2runtime PRIVATE -O2 -g -Wall -Wno-unused-function)

# ps2_windows_program(TARGET): what a program built on the runtime needs on Windows (nothing elsewhere): its manifest
# (runtime/windows/program.manifest: UTF-8 as the narrow code page, so the runtime's UTF-8 paths work with fopen; long paths;
# per-monitor DPI), and SDL3.dll copied beside it
function(ps2_windows_program target)
    if(NOT WIN32)
        return()
    endif()
    set(PS2_WINDOWS_MANIFEST ${PS2_RUNTIME_ROOT}/runtime/windows/program.manifest)
    set(rc ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
    configure_file(${PS2_RUNTIME_ROOT}/runtime/windows/program.rc.in ${rc} @ONLY)
    target_sources(${target} PRIVATE ${rc})
    set_source_files_properties(${rc} PROPERTIES OBJECT_DEPENDS ${PS2_WINDOWS_MANIFEST})
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:${target}>
        VERBATIM)
endfunction()

# The IPU's test on a real movie (runtime/tests/ipu/main.cpp): built when asked, `ninja ps2_ipu_movie`
add_executable(ps2_ipu_movie EXCLUDE_FROM_ALL
    runtime/tests/ipu/ee.cpp
    runtime/tests/ipu/main.cpp
    runtime/tests/ipu/player.cpp
    runtime/tests/ipu/sfd.cpp
    runtime/tests/no_game.cpp
    runtime/tests/no_vu1.cpp
)
target_link_libraries(ps2_ipu_movie PRIVATE ps2runtime)
ps2_windows_program(ps2_ipu_movie)
target_compile_options(ps2_ipu_movie PRIVATE -O2 -g -Wall)

# AVE-TCP's stand-in against a local server (runtime/tests/avetcp/main.cpp): `ninja ps2_avetcp_test`, then run it
add_executable(ps2_avetcp_test EXCLUDE_FROM_ALL runtime/tests/avetcp/main.cpp runtime/tests/no_game.cpp runtime/tests/no_vu1.cpp)
target_link_libraries(ps2_avetcp_test PRIVATE ps2runtime)
ps2_windows_program(ps2_avetcp_test)
target_compile_options(ps2_avetcp_test PRIVATE -O2 -g -Wall)

# The host's own parts (platform.h): the address space, the stack switches and longjmps, the fault handler, the log, the thread
# times (runtime/tests/platform/main.cpp): `ninja ps2_platform_test`, then run it
add_executable(ps2_platform_test EXCLUDE_FROM_ALL runtime/tests/platform/main.cpp runtime/tests/no_vu1.cpp)
target_link_libraries(ps2_platform_test PRIVATE ps2runtime)
ps2_windows_program(ps2_platform_test)
target_include_directories(ps2_platform_test PRIVATE runtime/src)
target_compile_options(ps2_platform_test PRIVATE -O2 -g -Wall)

# ps2_recompile(TARGET CONFIG file.toml DISC image EXECUTABLE name [FILES n] [GENERATED folder GENERATED_DEPENDS files...])
#
# Copies the executable out of your disc image at build time, recompiles it (and the code overlays its config names, read
# from the disc, or the config's generated overlays, read from GENERATED: made at build time from GENERATED_DEPENDS) to C in
# the build folder, and makes a library of it. Nothing of the game's goes in a source folder.
function(ps2_recompile target)
    cmake_parse_arguments(ARG "" "CONFIG;DISC;EXECUTABLE;FILES;GENERATED;REPLACE" "GENERATED_DEPENDS" ${ARGN})
    if(NOT ARG_FILES)
        set(ARG_FILES 48)
    endif()
    if(NOT ARG_DISC)
        message(FATAL_ERROR "ps2_recompile: no disc image given (DISC)")
    endif()
    set(out ${CMAKE_CURRENT_BINARY_DIR}/generated/${target})
    set(elf ${CMAKE_CURRENT_BINARY_DIR}/generated/${ARG_EXECUTABLE})
    set(sources ${out}/table.c)
    math(EXPR last "${ARG_FILES} - 1")
    foreach(n RANGE ${last})
        string(LENGTH "${n}" len)
        if(len EQUAL 1)
            set(name "00${n}")
        elseif(len EQUAL 2)
            set(name "0${n}")
        else()
            set(name "${n}")
        endif()
        list(APPEND sources ${out}/code_${name}.c)
    endforeach()
    file(GLOB recomp_py ${PS2_RUNTIME_ROOT}/recomp/*.py)
    add_custom_command(
        OUTPUT ${elf}
        COMMAND ${PS2_PYTHON} ${PS2_RUNTIME_ROOT}/tools/disc.py get ${ARG_DISC} ${ARG_EXECUTABLE} ${elf}
        DEPENDS ${PS2_RUNTIME_ROOT}/tools/disc.py
        COMMENT "Reading ${ARG_EXECUTABLE} from the disc"
        VERBATIM)
    set(generated)
    if(ARG_GENERATED)
        set(generated --generated ${ARG_GENERATED})
    endif()
    # REPLACE: a TOML file of functions the game's own ported source stands in for (recomp.py's --replace)
    set(replace)
    if(ARG_REPLACE)
        set(replace --replace ${ARG_REPLACE})
    endif()
    add_custom_command(
        OUTPUT ${sources} ${out}/funcs.h
        COMMAND ${PS2_PYTHON} ${PS2_RUNTIME_ROOT}/recomp/recomp.py ${ARG_CONFIG} ${elf} ${out} --files ${ARG_FILES}
                --disc ${ARG_DISC} ${generated} ${replace}
        DEPENDS ${elf} ${ARG_CONFIG} ${ARG_REPLACE} ${recomp_py} ${PS2_RUNTIME_ROOT}/tools/disc.py ${ARG_GENERATED_DEPENDS}
        COMMENT "Recompiling ${ARG_EXECUTABLE}"
        VERBATIM)
    add_library(${target} STATIC ${sources})
    target_include_directories(${target} PRIVATE ${out})
    target_link_libraries(${target} PUBLIC ps2runtime)
    # MIPS integer arithmetic wraps; the generated code is big, so it's optimised but not hard
    target_compile_options(${target} PRIVATE -O1 -fwrapv -fno-strict-aliasing -Wno-unused-label -Wno-unused-variable
                           -Wno-unused-value -Wno-tautological-compare
                           $<$<OR:$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>:-Wno-parentheses-equality>)

    # VU1's programs, translated from the executable's .vutext (recomp/vutranslate.py; hw/ee/vu1translate.h)
    set(vu1 ${out}/vu1programs.cpp)
    foreach(shard RANGE 7)
        list(APPEND vu1 ${out}/vu1programs_${shard}.cpp)
    endforeach()
    add_custom_command(
        OUTPUT ${vu1}
        COMMAND ${PS2_PYTHON} ${PS2_RUNTIME_ROOT}/recomp/vutranslate.py ${elf} ${out}/vu1programs.cpp --config ${ARG_CONFIG}
        DEPENDS ${elf} ${ARG_CONFIG} ${PS2_RUNTIME_ROOT}/recomp/vutranslate.py ${PS2_RUNTIME_ROOT}/recomp/vudecode.py
        COMMENT "Translating ${ARG_EXECUTABLE}'s VU1 programs"
        VERBATIM)
    target_sources(${target} PRIVATE ${vu1})
    set_source_files_properties(${vu1} PROPERTIES COMPILE_OPTIONS
        "-O2;-g0;-std=c++20;-ffp-contract=off;${PS2_CLANG_ONLY};-Wno-unused-variable;-Wno-unused-label;-Wno-unused-but-set-variable")
endfunction()
