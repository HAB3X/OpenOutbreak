// How bright each part of a picture is on average: drawing/calm.c.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
#include "filter.glsl"
#include "light_code.glsl"

const int LOOKS = 16;                        // across and down

void main() {
    float sum = 0.0;
    for (int i = 0; i < LOOKS * LOOKS; i++) {
        vec2 at = (vec2(i % LOOKS, i / LOOKS) + 0.5) / float(LOOKS) - 0.5;
        sum += dot(textureLod(picture, place + at * size.xy, 0.0).rgb, vec3(0.3, 0.59, 0.11));
    }
    result = light_code(sum / float(LOOKS * LOOKS));
}
