// MeshLamps of drawing/mesh_block.h, number for number.
struct Lamp {
    vec4 place_reach, colour, ambient;       // colour.w: the range of a flash, 0 for a lamp (lamps.h). ambient.w: the lamp's number
};
layout(std140, set = 1, binding = 2) uniform Lamps {
    uint lamp_count, face;                   // face: which way the flash looks, 0 to 5, while the bodies are drawn as it sees them
    int throws_shadows;                      // the number of the lamp that does, or -1
    float back_from_w;
    vec4 lens;                               // back from the screen to the camera's space: 1 / the scale across and down, then what is added for each unit of depth
    vec4 flash;                              // where the lamp that throws shadows is, as the camera sees it. w: the longest distance it is asked about, 0 without a flash
    Lamp lamps[64];
};

// Where a corner is as the camera sees it, from its place on the screen before the division by w. So it is the same for a mesh with bones and one without.
vec3 seen_by_camera(vec4 screen) {
    float z = screen.w * back_from_w;
    return vec3((screen.xy - lens.zw * z) * lens.xy, z);
}
