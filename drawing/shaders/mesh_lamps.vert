// One corner of a mesh whose light is worked out for each dot (mesh_lamps.glsl): the way goes on evenly over the surface, not over the picture.
#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 facing;
layout(location = 2) in uvec4 which_bones;
layout(location = 3) in vec4 own_colour;
layout(location = 4) in vec2 place_in_texture;
layout(location = 5) in uint blended;
layout(location = 6) in vec4 weights;
layout(location = 7) in vec4 part;

layout(location = 0) out vec2 out_texture_place;
layout(location = 1) out vec3 out_place;                     // where the lights are: in the mesh's own space, or with bones in the camera's
layout(location = 2) out vec4 out_facing;                    // w: its length
layout(location = 3) flat out vec4 out_part;
layout(location = 4) out vec4 out_clip;
layout(location = 5) out vec3 out_outside_away_fog;          // outside: as in mesh.vert. away: how far from the camera. fog: of the corner, times w
// With a painted light (LIGHTS_ONE_NEAR): that light, and the paint. Both times w, as in mesh.vert, so that the painted light stays as it is without a flash.
layout(location = 6) out vec3 out_painted;
layout(location = 7) out vec4 out_own;
layout(location = 8) out vec3 out_seen_by_camera;
#include "mesh_corner.glsl"
#include "lamps_block.glsl"
#include "moving_part.glsl"

const float DEPTHS = 33554432.0;                             // depth.h: a scene has the farther half

void main() {
    vec3 at = place, towards = facing;
    if ((rules & WITH_BONES) != 0u)
        follow_bones(at, towards, which_bones, weights, blended != 0u);
    vec4 screen = through(to_screen, at);
    out_seen_by_camera = seen_by_camera(screen);
    if ((rules & IN_STEPS) != 0u && screen.w > 0.0)
        screen.xy = trunc(screen.xy / screen.w * 16.0) / 16.0 * screen.w;
    gl_Position = vec4(screen.xy * target.xy + target.zw * screen.w, screen.z / DEPTHS, screen.w);
    out_texture_place = scroll[0].xy * place_in_texture.x + scroll[1].xy * place_in_texture.y + scroll[2].xy;
    out_place = at;
    out_facing = vec4(towards, length(towards));
    out_part = part_in_use(part);
    out_clip = through(to_clip, at);
    float fog_left = (rules & WITH_FOG) != 0u ? floor(clamp((fog.x - screen.w) * fog.y * 255.0, 0.0, 255.0)) : 255.0;
    out_outside_away_fog = vec3(any(greaterThan(abs(out_clip.xyz), vec3(abs(out_clip.w)))) ? 1.0 : 0.0, screen.w, fog_left * screen.w);
    out_painted = trunc(min(ambient.rgb * own_colour.rgb, FULL) * fade.rgb) * screen.w;
    out_own = vec4(own_colour.rgb, min(own_colour.a, FULL)) * screen.w;
}
