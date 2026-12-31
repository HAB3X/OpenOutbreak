// One corner of a body as a flash sees it (flash_shadows.h).
#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 facing;
layout(location = 2) in uvec4 which_bones;
layout(location = 4) in vec2 place_in_texture;
layout(location = 5) in uint blended;
layout(location = 6) in vec4 weights;

layout(location = 0) out float out_away;
layout(location = 1) out vec2 out_texture_place;
#include "mesh_corner.glsl"
#include "lamps_block.glsl"
#include "flash_faces.glsl"

void main() {
    vec3 at = place, towards = facing;
    if ((rules & WITH_BONES) != 0u)
        follow_bones(at, towards, which_bones, weights, blended != 0u);
    vec3 seen = along_face(seen_by_camera(through(to_screen, at)) - flash.xyz, face);
    gl_Position = vec4((seen.x + (2.0 * float(face) + 1.0 - FACES) * seen.z) / FACES, seen.y, NEAREST, seen.z);
    out_away = seen.z;
    out_texture_place = scroll[0].xy * place_in_texture.x + scroll[1].xy * place_in_texture.y + scroll[2].xy;
}
