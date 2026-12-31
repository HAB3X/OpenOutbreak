// Nothing but where a surface is, for its depth.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 texture_place;
layout(location = 4) in vec4 clip;
layout(location = 5) in vec3 outside_away_fog;
layout(location = 0) out vec4 result;
#include "texture.glsl"
#include "mesh_constants.glsl"
#include "solid.glsl"

void main() {
    if (!is_solid())
        discard;
    result = vec4(0.0);
}
