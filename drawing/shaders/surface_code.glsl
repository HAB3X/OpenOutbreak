// Which surface a dot of the picture of shadows belongs to, in three bytes: how far it is from the camera, and which way it faces.
const float FARTHEST = 16384.0;

vec3 surface_code(float away, vec3 way) {
    float part = clamp(away / FARTHEST, 0.0, 0.9999) * 256.0;
    way /= abs(way.x) + abs(way.y) + abs(way.z);            // folded onto a square, 16 steps each way
    vec2 flat_way = way.z >= 0.0 ? way.xy : (1.0 - abs(way.yx)) * vec2(way.x >= 0.0 ? 1.0 : -1.0, way.y >= 0.0 ? 1.0 : -1.0);
    vec2 steps = floor(clamp(flat_way * 0.5 + 0.5, 0.0, 1.0) * 15.0 + 0.5);
    return vec3(floor(part), floor(fract(part) * 256.0), steps.x * 16.0 + steps.y) / 255.0;
}

float away_of(vec3 code) { return (floor(code.r * 255.0 + 0.5) + floor(code.g * 255.0 + 0.5) / 256.0) / 256.0 * FARTHEST; }

vec3 way_of(vec3 code) {
    float both = floor(code.b * 255.0 + 0.5);
    vec2 flat_way = vec2(floor(both / 16.0), mod(both, 16.0)) / 15.0 * 2.0 - 1.0;
    vec3 way = vec3(flat_way, 1.0 - abs(flat_way.x) - abs(flat_way.y));
    if (way.z < 0.0)
        way.xy = (1.0 - abs(way.yx)) * vec2(way.x >= 0.0 ? 1.0 : -1.0, way.y >= 0.0 ? 1.0 : -1.0);
    return normalize(way);
}
