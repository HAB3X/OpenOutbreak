// SMAA, last: the picture, mixed at its edges.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
layout(binding = 1) uniform sampler2D weights;
#include "smaa.glsl"

void main() {
    vec4 beside;
    SMAANeighborhoodBlendingVS(place, beside);
    result = SMAANeighborhoodBlendingPS(place, beside, picture, weights);
}
