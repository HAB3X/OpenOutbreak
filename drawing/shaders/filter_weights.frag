// SMAA, second: the edges' shapes, and from its tables how much of a neighbour each dot takes.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D edges;
layout(binding = 1) uniform sampler2D areas;
layout(binding = 2) uniform sampler2D lengths;
#include "smaa.glsl"

void main() {
    vec2 dot_place;
    vec4 beside[3];
    SMAABlendingWeightCalculationVS(place, dot_place, beside);
    result = SMAABlendingWeightCalculationPS(place, dot_place, beside, edges, areas, lengths, vec4(0.0));
}
