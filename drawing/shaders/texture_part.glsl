// A place in the texture, moved away from the edge of its part as far as a smaller copy reaches over it. The texture itself, copy 0, needs nothing.
vec2 inside_part(vec2 at, vec4 part) {
    vec2 size = part.zw - part.xy;
    float copies = max(textureQueryLod(picture, at).x, 0.0);
    vec2 reach = min((exp2(copies) - 1.0) / vec2(textureSize(picture, 0)), size / 3.0);
    vec2 kept = clamp(at, part.xy + reach, part.zw - reach);
    return mix(at, kept, lessThan(size, vec2(0.99)));        // a part as wide as the texture has no neighbour there
}
