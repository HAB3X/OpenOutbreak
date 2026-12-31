// How much of the flash reaches a surface past what stands in its light: red. Which surface it is: the other three (surface_code.glsl).
#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 texture_place;
layout(location = 1) in vec3 place;
layout(location = 2) in vec4 facing;
layout(location = 4) in vec4 clip;
layout(location = 5) in vec3 outside_away_fog;
layout(location = 8) in vec3 place_for_camera;
layout(location = 0) out vec4 result;
#include "texture.glsl"
#include "mesh_constants.glsl"
#include "solid.glsl"
#include "one_over.glsl"
#include "lamps_block.glsl"
#include "flash_faces.glsl"
#include "flash_strength.glsl"
#include "surface_code.glsl"
layout(set = 2, binding = 0) uniform sampler2D seen_by_flash;

// How much of the flash reaches this dot, 0 to 1. A flash is as large as a hand, so the edge of a shadow is the softer the further it falls behind what throws it.
const float SIZE_OF_FLASH = 14.0;
// The dot asks from a little above its surface, towards the flash: a floor may not lie in its own shadow, nor in that of a stain or a leaf painted on a layer above it.
const float LIFTED = 8.0;
vec3 surface;                                // which way it faces, as the camera sees it; either way round
const int LOOKS = 48, FIRST_LOOKS = 16;     // most dots lie in full light or full shadow, where the first looks agree
const float SOFTEST = 26.0;                  // in dots of what the flash sees

float nearest_at(vec2 at, uint which, float side) {
    ivec2 dot_there = ivec2(clamp(at, vec2(0.0), vec2(side - 1.0))) + ivec2(int(which) * int(side), 0);
    float part = unpacked(texelFetch(seen_by_flash, dot_there, 0));
    return part == 0.0 ? 1.0e9 : part * flash.w;
}

// How wide the edge of a shadow is, in those dots, at the distance z of something that is behind another at the distance of `thrower`.
float softness(float z, float thrower, float dots_each) { return clamp(SIZE_OF_FLASH * (z - thrower) / thrower * dots_each * 0.5, 1.0, SOFTEST); }

vec2 spread(int i, int all, float turn) {    // evenly over a round, each next look turned by the golden angle
    float angle = float(i) * 2.3999632 + turn;
    return sqrt((float(i) + 0.5) / float(all)) * vec2(cos(angle), sin(angle));
}

float past_bodies() {
    vec3 way = place_for_camera - flash.xyz;
    way -= surface * (LIFTED * sign(dot(surface, way)));
    uint which = face_towards(way);
    vec3 seen = along_face(way, which);
    float side = float(textureSize(seen_by_flash, 0).y), dots_each = 0.5 * side / seen.z;    // dots_each: for a unit of length at this distance
    vec2 at = (seen.xy / seen.z * vec2(0.5, -0.5) + 0.5) * side;
    float mine = seen.z * 0.99 - 1.0;
    float turn = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
    float sum = 0.0, found = 0.0, widest = softness(seen.z, NEAREST, dots_each);         // else an edge would be cut off where nothing is found
    for (int i = 0; i < FIRST_LOOKS; i++) {
        float there = nearest_at(at + spread(i, FIRST_LOOKS, turn) * widest, which, side);
        if (there < mine)
            sum += there, found += 1.0;
    }
    bool agree = found == 0.0 || found == float(FIRST_LOOKS);
    float thrower = sum / max(found, 1.0), soft = softness(seen.z, thrower, dots_each), lit = 0.0;
    for (int i = 0; i < LOOKS && !agree; i++)
        lit += nearest_at(at + spread(i, LOOKS, turn) * soft, which, side) < mine ? 0.0 : 1.0;
    return agree ? (found == 0.0 ? 1.0 : 0.0) : lit / float(LOOKS);
}

// Whether the flash can be seen on this surface at all: whether it faces the flash, and is not too far away.
bool is_reached() {
    bool reached = false;
    for (uint n = 0u; n < lamp_count; n++) {
        vec3 to_flash = lamps[n].place_reach.xyz - place;
        bool shines = dot(to_flash, facing.xyz) > 0.0 && strength_of_flash(length(to_flash), lamps[n].colour.w, lamps[n].place_reach.w) > 0.002;
        reached = reached || (shines && int(lamps[n].ambient.w) == throws_shadows);
    }
    return reached;
}

void main() {
    vec3 across = cross(dFdx(place_for_camera), dFdy(place_for_camera));
    surface = across * one_over(length(across));
    bool is_there = is_solid();
    result = vec4(is_reached() ? past_bodies() : 1.0, surface_code(outside_away_fog.y, surface));
    if (!is_there)                           // not before the lamps are read, as in mesh_lamps.glsl
        discard;
}
