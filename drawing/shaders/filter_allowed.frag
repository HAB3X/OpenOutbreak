// How bright each part may be: as it is, but only a little brighter than it was allowed to be in the picture before. drawing/calm.c
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D light;
layout(binding = 1) uniform sampler2D before;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 result;
layout(std140, set = 1, binding = 0) uniform Constants { vec4 size, rises; };
#include "light_code.glsl"

void main() { result = light_code(min(light_of(texture(light, place)), light_of(texture(before, place)) + rises.x)); }
