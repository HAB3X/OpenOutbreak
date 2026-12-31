// One corner of a mesh, as the game's graphics program for it would place and light it.
#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 facing;
layout(location = 2) in uvec4 which_bones;
layout(location = 3) in vec4 own_colour;
layout(location = 4) in vec2 place_in_texture;
layout(location = 5) in uint blended;
layout(location = 6) in vec4 weights;
layout(location = 7) in vec4 part;                           // of the texture: left, top, right, bottom (texture_parts.h)

// The PS2 spreads colours and fog evenly over the picture, not over the surface as a card does. A card can do the first too, but not every
// one does it right in a triangle that reaches past the picture. So each value goes out times w, and the fragment shader divides it
// by what comes of w.
layout(location = 0) out vec2 out_texture_place;
layout(location = 1) out vec4 out_colour;
layout(location = 2) out vec3 out_fog_outside_w;             // outside: above 0 anywhere in a triangle with a corner outside the drawing box
layout(location = 3) flat out vec4 out_part;
#include "mesh_corner.glsl"
#include "moving_part.glsl"

const float DEPTHS = 33554432.0;                             // depth.h: a scene has the farther half

void main() {
    Corner corner;
    if ((rules & READY) != 0u)
        corner = Corner(vec4(place, facing.x), vec4(0.0), place_in_texture, own_colour, facing.y);
    else
        corner = shade_corner(place, facing, which_bones, own_colour, place_in_texture, blended != 0u, weights);
    vec4 screen = corner.screen;
    if ((rules & IN_STEPS) != 0u && screen.w > 0.0)
        screen.xy = trunc(screen.xy / screen.w * 16.0) / 16.0 * screen.w;
    gl_Position = vec4(screen.xy * target.xy + target.zw * screen.w, screen.z / DEPTHS, screen.w);
    out_texture_place = corner.texture_place;
    out_part = part_in_use(part);
    float outside = any(greaterThan(abs(corner.clip.xyz), vec3(abs(corner.clip.w)))) ? 1.0 : 0.0;
    out_colour = corner.colour * screen.w;
    out_fog_outside_w = vec3(floor(corner.fog) * screen.w, outside, screen.w);       // the PS2 takes the fog as a whole number
}
