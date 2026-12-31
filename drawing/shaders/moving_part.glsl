// The part's place in the texture as this mesh uses it now: a moving texture takes it along.
vec4 part_in_use(vec4 part) {
    if ((rules & READY) != 0u)
        return part;
    vec2 a = scroll[0].xy * part.x + scroll[1].xy * part.y + scroll[2].xy, b = scroll[0].xy * part.z + scroll[1].xy * part.w + scroll[2].xy;
    return vec4(min(a, b), max(a, b));
}
