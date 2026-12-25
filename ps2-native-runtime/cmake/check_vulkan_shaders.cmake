# The vulkan_shaders_fresh test: are the committed Vulkan shaders (hw/hw/shaders/vulkan/generated/vulkanshaders.cpp) made from the
# shader sources as they are now? Run as
#   cmake -DCOMMITTED=file.cpp -DSHADER_DIR=dir -DEMBED_SCRIPT=file [-DBUILT=file.cpp] -P check_vulkan_shaders.cmake
# 1. The fingerprint of the sources (cmake/vulkan_shaders_hash.cmake) must be the one in the committed file: no glslc needed.
# 2. With BUILT, the file this build's glslc made: when it is the same glslc version as the committed file's, the two must be byte
#    for byte the same; when it is another version the bodies are not compared (SPIR-V differs between versions), and that is said.
include(${CMAKE_CURRENT_LIST_DIR}/vulkan_shaders_hash.cmake)
ps2_vulkan_shaders_hash(current ${SHADER_DIR} ${EMBED_SCRIPT})
file(STRINGS ${COMMITTED} head LIMIT_COUNT 3)
string(REGEX MATCH "source-hash: ([0-9a-f]+)" matched "${head}")
set(committedHash "${CMAKE_MATCH_1}")
string(REGEX MATCH "glslc: ([^;]*)" matched "${head}")
set(committedTool "${CMAKE_MATCH_1}")
if(NOT committedHash STREQUAL current)
    message(FATAL_ERROR "The committed Vulkan shaders are stale: they were made from sources with fingerprint ${committedHash}, the sources now "
                        "have ${current}. Run tools/make_vulkan_shaders.sh and commit hw/hw/shaders/vulkan/generated/.")
endif()
message(STATUS "The committed Vulkan shaders are made from these sources (${current})")
if(BUILT AND EXISTS ${BUILT})
    file(STRINGS ${BUILT} builtHead LIMIT_COUNT 3)
    string(REGEX MATCH "glslc: ([^;]*)" matched "${builtHead}")
    set(builtTool "${CMAKE_MATCH_1}")
    if(builtTool STREQUAL committedTool)
        file(READ ${BUILT} builtText)
        file(READ ${COMMITTED} committedText)
        if(NOT builtText STREQUAL committedText)
            message(FATAL_ERROR "The committed Vulkan shaders differ from what this build's glslc (${builtTool}) makes from the same sources. "
                                "Run tools/make_vulkan_shaders.sh and commit hw/hw/shaders/vulkan/generated/.")
        endif()
        message(STATUS "This build's glslc (${builtTool}) makes the committed shaders byte for byte")
    else()
        message(STATUS "This build's glslc (${builtTool}) is not the one the committed shaders were made with (${committedTool}): "
                       "the SPIR-V is not compared, the sources' fingerprint is")
    endif()
endif()
