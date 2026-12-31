// The picture, darker where it is brighter than allowed: drawing/calm.c.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
layout(binding = 1) uniform sampler2D light;
layout(binding = 2) uniform sampler2D allowed;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 result;
#include "light_code.glsl"

void main() {
    vec3 colour = texture(picture, place).rgb;           // read in the order of their numbers: tools/shaders.py
    float now = light_of(texture(light, place)), may_be = light_of(texture(allowed, place));
    result = vec4(colour * (now > may_be ? may_be / now : 1.0), 1.0);
}
