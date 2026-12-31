// A picture at another size.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
#include "filter.glsl"

// Four looks, each of them mixed from four dots by the card, that together cover this dot's part of the source. At the same size they fall on one dot,
// and nothing is mixed.
void main() {
    vec2 covered = abs(vec2(dFdx(place.x), dFdy(place.y))), apart = max(covered - size.xy, 0.0) / 2.0;
    result = (texture(picture, place - apart) + texture(picture, place + apart * vec2(1.0, -1.0)) +
              texture(picture, place + apart * vec2(-1.0, 1.0)) + texture(picture, place + apart)) / 4.0;
}
