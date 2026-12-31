// What the game's graphics programs do to one corner of a mesh: shade_corner of drawing/mesh_programs.c, which is tested against the
// original and is what this is tested against.
#include "mesh_constants.glsl"

struct Bone {
    vec4 place[4], facing[3];
};
layout(std140, set = 1, binding = 1) uniform Bones { Bone bones[32]; };

struct Corner {
    vec4 screen, clip;
    vec2 texture_place;
    vec4 colour;
    float fog;
};

#include "one_over.glsl"

vec4 through(vec4 rows[4], vec3 place) { return rows[0] * place.x + rows[1] * place.y + rows[2] * place.z + rows[3]; }

void follow_bones(inout vec3 place, inout vec3 facing, uvec4 which, vec4 weights, bool blended) {
    if (!blended) {
        Bone bone = bones[which.x];
        place = through(bone.place, place).xyz;
        facing = bone.facing[0].xyz * facing.x + bone.facing[1].xyz * facing.y + bone.facing[2].xyz * facing.z;
        return;
    }
    vec4 rows[4];
    for (int i = 0; i < 4; i++)
        rows[i] = bones[which.x].place[i] * weights.x + bones[which.y].place[i] * weights.y + bones[which.z].place[i] * weights.z
                  + bones[which.w].place[i] * weights.w;
    place = through(rows, place).xyz;
    facing = rows[0].xyz * facing.x + rows[1].xyz * facing.y + rows[2].xyz * facing.z;
    facing *= one_over(sqrt(dot(facing, facing)));
}

// Not before the bones: Metal counts the blocks in the order of their first use (metal.m).
#include "mesh_lights.glsl"

vec4 lit_colour(vec3 place, vec3 facing, vec4 own) {
    if (lights == LIGHTS_NONE)
        return own;
    if (lights == LIGHTS_ONE_COLOUR)
        return vec4(min(material.rgb * FULL, FULL), material.a);
    if (lights == LIGHTS_ONE_NEAR) {
        float weakened, amount = light_on(0, true, place, facing, weakened);
        vec3 lit = min(light_colour[0].rgb * FULL, FULL) * amount + light_ambient[0].rgb * own.rgb;
        return min(vec4(lit * weakened + ambient.rgb * own.rgb, own.a), FULL);
    }
    return vec4(far_and_near_lights(place, facing, lights != LIGHTS_THREE_FAR), material.a);
}

Corner shade_corner(vec3 place, vec3 facing, uvec4 which, vec4 own, vec2 texture_place, bool blended, vec4 weights) {
    Corner corner;
    if ((rules & WITH_BONES) != 0u)
        follow_bones(place, facing, which, weights, blended);
    corner.screen = through(to_screen, place);
    corner.clip = through(to_clip, place);
    corner.texture_place = scroll[0].xy * texture_place.x + scroll[1].xy * texture_place.y + scroll[2].xy;
    corner.colour = trunc(lit_colour(place, facing, own) * fade);
    corner.fog = (rules & WITH_FOG) != 0u ? clamp((fog.x - corner.screen.w) * fog.y * 255.0, 0.0, 255.0) : 255.0;
    return corner;
}
