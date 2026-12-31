// The constants of one mesh, for both of its shaders. The first part is MeshConstants of mesh_programs.h, row for row.
layout(std140, set = 1, binding = 0) uniform Constants {
    vec4 to_screen[4], to_clip[4], viewport[4];
    vec4 scroll[3];
    vec4 fade, ambient, fog;
    vec4 light[3], reach, light_colour[3], light_ambient[3];
    vec4 material, material_ambient;
    vec4 target;                   // from the PS2's drawing area to the target: x and y are scales, z and w what is added
    vec4 fog_colour;               // 0 to 255
    uint lights, rules, effects;   // Lights of mesh_programs.h, MESH_ numbers, EFFECT_ numbers of graphics.h
};
const uint LIGHTS_NONE = 0u, LIGHTS_ONE_COLOUR = 1u, LIGHTS_THREE_FAR = 2u, LIGHTS_ONE_NEAR = 3u;
const uint WITH_BONES = 1u, READY = 2u, BACK_HIDDEN = 4u, WITH_FOG = 8u, IN_STEPS = 16u, CUT_BY_DOT = 32u;
