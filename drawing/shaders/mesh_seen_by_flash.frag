// How far something is from the flash. The holes in its texture let the light through.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in float away;
layout(location = 1) in vec2 texture_place;
layout(location = 0) out vec4 result;
#include "texture.glsl"
#include "mesh_constants.glsl"
#include "lamps_block.glsl"
#include "flash_faces.glsl"

void main() {
    // The constants before the lamps: Metal counts the blocks in the order of their first use (metal.m).
    bool is_hole = (effects & TEXTURE) != 0u && !alpha_passes(picture_colour(texture_place * vec2(textureSize(picture, 0)), effects | SHARP).a, effects);
    result = packed(away / flash.w);
    if (is_hole)
        discard;                             // last, as in mesh_lamps.glsl
}
