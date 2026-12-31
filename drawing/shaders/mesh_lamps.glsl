// What mesh_lamps.frag and mesh_lamps_samples.frag do: the light of mesh_corner.glsl for each dot, with every lamp around (lamps.h). WHERE says at which place
// of a dot that has samples.
layout(location = 0) WHERE in vec2 texture_place;
layout(location = 1) WHERE in vec3 place;
layout(location = 2) WHERE in vec4 facing;
layout(location = 3) flat in vec4 part;
layout(location = 4) WHERE in vec4 clip;
layout(location = 5) WHERE in vec3 outside_away_fog;
layout(location = 6) WHERE in vec3 painted;
layout(location = 7) WHERE in vec4 own;
layout(location = 8) WHERE in vec3 place_for_camera;
layout(location = 0) out vec4 result;
#include "texture.glsl"
#include "mesh_constants.glsl"
#include "one_over.glsl"
#include "mesh_lights.glsl"
#include "texture_part.glsl"
#include "left_out.glsl"

#include "lamps_block.glsl"
#include "flash_faces.glsl"
#include "flash_strength.glsl"
#include "surface_code.glsl"
layout(set = 2, binding = 0) uniform sampler2D shadows;
float fwidth_of_away;
vec3 surface;                                // which way it faces, as the camera sees it

// How much of the flash reaches this dot, 0 to 1, from the picture of shadows (mesh_shadows.frag), which is half as wide and high: a mix of the four dots around it,
// but only of those that belong to the same surface, so that no shadow runs over an edge.
float past_things() {
    const float SAME_WAY = 0.85;
    float away = outside_away_fog.y, may_differ = 0.01 * away + 2.0 * fwidth_of_away, sum = 0.0, whole = 0.0, least = 1.0e9, at_least = 1.0;
    vec2 at = gl_FragCoord.xy * 0.5 - 0.5, first = floor(at), part_of = at - first;
    ivec2 last = textureSize(shadows, 0) - 1;
    for (int i = 0; i < 4; i++) {
        ivec2 step_on = ivec2(i & 1, i >> 1);
        vec4 there = texelFetch(shadows, clamp(ivec2(first) + step_on, ivec2(0), last), 0);
        float differs = abs(away_of(there.gba) - away) / may_differ, turned = 1.0 - dot(way_of(there.gba), surface);
        float weight = (step_on.x == 1 ? part_of.x : 1.0 - part_of.x) * (step_on.y == 1 ? part_of.y : 1.0 - part_of.y) + 0.001;
        if (differs <= 1.0 && turned <= 1.0 - SAME_WAY)
            sum += there.r * weight, whole += weight;
        if (there.gba == vec3(0.0))          // nothing solid is there
            continue;
        if (differs + 4.0 * turned < least)
            least = differs + 4.0 * turned, at_least = there.r;
    }
    return whole > 0.0 ? sum / whole : at_least;
}

// Where a flash makes a surface brighter than the PS2 can, it goes a third over its texture's colour at most, so that nothing burns out.
vec3 held(vec3 light_here) {
    const float MOST_OVER = 0.35 * FULL;
    vec3 over = max(light_here - FULL, 0.0);
    return min(light_here, FULL) + MOST_OVER * (1.0 - exp(-over / MOST_OVER));
}

// takes: how much of a lamp's colour the surface gives back; takes_everywhere: of its light that has no direction.
vec3 sum_of_lamps(vec3 towards, vec3 takes, vec3 takes_everywhere) {
    vec3 sum = vec3(0.0);
    for (uint n = 0u; n < lamp_count; n++) {
        vec3 to_lamp = lamps[n].place_reach.xyz - place;
        float away = length(to_lamp), towards_it = max(dot(to_lamp * one_over(away), towards), 0.0);
        vec3 whole = min(takes * lamps[n].colour.rgb * FULL, FULL) * towards_it + min(takes_everywhere * lamps[n].ambient.rgb, FULL);
        float weakened = min(lamps[n].place_reach.w * one_over(away), 1.0);          // as the game has it
        vec3 here = whole * weakened;
        if (lamps[n].colour.w > 0.0) {
            here = whole * strength_of_flash(away, lamps[n].colour.w, lamps[n].place_reach.w);
            if (int(lamps[n].ambient.w) == throws_shadows && max(max(here.r, here.g), here.b) > 0.25)     // less would not be seen
                here *= past_things();
        }
        sum += here;
    }
    return sum;
}

vec4 body_light(vec3 towards) {
    bool with_near = lights != LIGHTS_THREE_FAR;
    vec3 sum = sum_of_lights(place, towards, with_near) + sum_of_lamps(towards, material.rgb, material_ambient.rgb) + light_everywhere(with_near);
    return vec4(flash.w > 0.0 ? held(sum) : min(sum, FULL), material.a) * fade;
}

vec4 painted_light(vec3 towards) {
    vec4 paint = own / outside_away_fog.y;
    vec3 light_here = painted / outside_away_fog.y + sum_of_lamps(towards, vec3(1.0), paint.rgb) * fade.rgb;
    return vec4(held(light_here), paint.a * fade.a);
}

void main() {
    vec3 across = cross(dFdx(place_for_camera), dFdy(place_for_camera));      // before anything is left out, as below
    surface = across * one_over(length(across));
    fwidth_of_away = fwidth(outside_away_fog.y);
    ivec4 smooth_colour = ivec4(0);
    if ((effects & SMOOTH) != 0u)
        smooth_colour = ivec4(textureGrad(picture, inside_part(texture_place, part), dFdx(texture_place), dFdy(texture_place)) * 255.0 + 0.5);
    // The light does not change how solid a dot is, so a hole in the texture is found before the light is worked out.
    float solid = lights == LIGHTS_ONE_NEAR ? own.a / outside_away_fog.y * fade.a : material.a * fade.a;
    ivec4 texture_colour = (effects & TEXTURE) == 0u ? ivec4(0) : (effects & SMOOTH) != 0u ? smooth_colour : picture_colour(texture_place * vec2(textureSize(picture, 0)), effects);
    ivec4 value = (effects & TEXTURE) != 0u ? times(texture_colour, vec4(solid + 1.0 / 256.0)) : ivec4(solid + 1.0 / 256.0);
    bool is_there = !is_left_out() && alpha_passes(value.a, effects);
    vec3 towards = facing.xyz * (facing.w * one_over(length(facing.xyz)));        // between two corners it would be too short
    vec4 colour = (lights == LIGHTS_ONE_NEAR ? painted_light(towards) : body_light(towards)) + 1.0 / 256.0;
    value = (effects & TEXTURE) != 0u ? times(texture_colour, colour) : ivec4(colour);
    if ((rules & WITH_FOG) != 0u) {
        float at_corners = outside_away_fog.z / outside_away_fog.y + 1.0 / 256.0, here = clamp((fog.x - outside_away_fog.y) * fog.y * 255.0, 0.0, 255.0);
        int left = int(lights == LIGHTS_ONE_NEAR ? at_corners : here);           // the room may not change with a flash but for its light
        value.rgb = (value.rgb * left + ivec3(fog_colour.rgb) * (255 - left)) >> 8;
    }
    // Only here, though it is known above: a dot that is gone has no lamps to read, and Mesa's software driver falls over that (docs/LIGHT.md).
    if (!is_there)
        discard;
    result = for_blend(value, effects);
}
