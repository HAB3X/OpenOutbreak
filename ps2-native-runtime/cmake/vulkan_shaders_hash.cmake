# A fingerprint of everything the Vulkan shaders are made from: the list (hw/hw/shaders/vulkan/shaders.txt), every shader source and
# include in that folder, and cmake/embed_spirv.cmake. The committed generated/vulkanshaders.cpp carries the fingerprint of the sources
# it was made from, so a change to a source without a new generated file is seen (at configure time without glslc, and by the
# vulkan_shaders_fresh test).
#   include(cmake/vulkan_shaders_hash.cmake)
#   ps2_vulkan_shaders_hash(hash ${shaderDir} ${embedScript})
function(ps2_vulkan_shaders_hash result shaderDir embedScript)
    file(GLOB sources ${shaderDir}/*.comp ${shaderDir}/*.vert ${shaderDir}/*.frag ${shaderDir}/*.glsl ${shaderDir}/shaders.txt)
    list(SORT sources)
    set(text "")
    foreach(source IN LISTS sources embedScript)
        file(SHA256 "${source}" one)
        get_filename_component(name "${source}" NAME)
        string(APPEND text "${name} ${one}\n")
    endforeach()
    string(SHA256 hash "${text}")
    set(${result} "${hash}" PARENT_SCOPE)
endfunction()
