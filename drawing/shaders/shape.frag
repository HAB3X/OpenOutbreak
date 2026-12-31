// The colour of one dot of a flat shape.
#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec2 texture_place;
layout(location = 1) in vec4 colour;
layout(location = 2) flat in uint effects;
layout(location = 0) out vec4 result;
#include "texture.glsl"

void main() {
    ivec4 smooth_colour = ivec4(0);                  // before anything is left out: the card compares with the dots beside
    if ((effects & SMOOTH) != 0u) {
        vec2 size = vec2(textureSize(picture, 0));
        smooth_colour = smooth_colour_at(texture_place / size, dFdx(texture_place) / size, dFdy(texture_place) / size, effects);
    }
    // A little is added because a colour that should be whole can come out just below it.
    vec4 whole = colour + 1.0 / 256.0;
    ivec4 value = ivec4(whole);
    if ((effects & TEXTURE) != 0u)
        value = times((effects & SOFT) != 0u ? soft_colour(texture_place) : (effects & SMOOTH) != 0u ? smooth_colour : picture_colour(texture_place, effects), whole);
    if (!alpha_passes(value.a, effects))
        discard;
    if ((effects & EVEN_RED) != 0u)
        value.r &= 254;
    result = for_blend(value, effects);
}
