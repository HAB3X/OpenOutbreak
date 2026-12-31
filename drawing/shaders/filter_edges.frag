// SMAA, first: where the colour jumps, to the left and up.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
#include "smaa.glsl"

void main() {
    vec4 beside[3];
    SMAAEdgeDetectionVS(place, beside);
    result = vec4(SMAAColorEdgeDetectionPS(place, beside, picture), 0.0, 0.0);
}
