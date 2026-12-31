// What both mesh.frag and mesh_samples.frag do. WHERE says at which place of a dot that has samples.
layout(location = 0) WHERE in vec2 texture_place;
layout(location = 1) WHERE in vec4 colour_times_w;
layout(location = 2) WHERE in vec3 fog_outside_w;
layout(location = 3) flat in vec4 part;                      // of the texture: left, top, right, bottom
layout(location = 0) out vec4 result;
#include "texture.glsl"
#include "mesh_constants.glsl"
#include "texture_part.glsl"

void main() {
    // Before anything is left out: the card compares with the dots beside to see how small the texture is here.
    ivec4 smooth_colour = ivec4(0);
    if ((effects & SMOOTH) != 0u)
        smooth_colour = smooth_colour_at(inside_part(texture_place, part), dFdx(texture_place), dFdy(texture_place), effects);
    // Where a program cuts such a triangle, the part inside comes ready-made (meshes.c). Cards do not agree on the colours of a cut.
    if (fog_outside_w.y > 0.0 || ((rules & BACK_HIDDEN) != 0u && !gl_FrontFacing))
        discard;
    vec4 colour = colour_times_w / fog_outside_w.z + 1.0 / 256.0;
    ivec4 value = ivec4(colour);
    if ((effects & TEXTURE) != 0u)
        value = times((effects & SMOOTH) != 0u ? smooth_colour : picture_colour(texture_place * vec2(textureSize(picture, 0)), effects), colour);
    int left = int(fog_outside_w.x / fog_outside_w.z + 1.0 / 256.0);     // 255: no fog. 0: nothing but fog
    if ((rules & WITH_FOG) != 0u)
        value.rgb = (value.rgb * left + ivec3(fog_colour.rgb) * (255 - left)) >> 8;
    if (!alpha_passes(value.a, effects))
        discard;
    result = for_blend(value, effects);
}
