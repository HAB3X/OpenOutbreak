// The six ways a flash looks to find what stands in its light: right, left, up, down, back, ahead. They lie side by side in one picture.
const float FACES = 6.0;
const float NEAREST = 45.0;                  // what is nearer is the gun, and the hand that holds it

// Across, down and ahead for one of them.
vec3 along_face(vec3 way, uint which) {
    switch (which) {
    case 0u: return vec3(way.z, way.y, way.x);
    case 1u: return vec3(way.z, way.y, -way.x);
    case 2u: return vec3(way.x, way.z, way.y);
    case 3u: return vec3(way.x, way.z, -way.y);
    case 4u: return vec3(way.x, way.y, way.z);
    }
    return vec3(way.x, way.y, -way.z);
}

uint face_towards(vec3 way) {
    vec3 size = abs(way);
    if (size.x >= size.y && size.x >= size.z)
        return way.x > 0.0 ? 0u : 1u;
    if (size.y >= size.z)
        return way.y > 0.0 ? 2u : 3u;
    return way.z > 0.0 ? 4u : 5u;
}

// A distance in a picture of four bytes a dot, and back.
vec4 packed(float part) {
    vec3 bytes = floor(fract(clamp(part, 0.0, 0.999999) * vec3(1.0, 256.0, 65536.0)) * 256.0);
    return vec4(bytes / 255.0, 1.0);
}
float unpacked(vec4 colour) { return dot(floor(colour.rgb * 255.0 + 0.5), vec3(1.0 / 256.0, 1.0 / 65536.0, 1.0 / 16777216.0)); }
