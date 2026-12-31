// What every fragment shader does with a texture and with the finished colour. The game's pictures count on the PS2's sums, which are in
// whole numbers and drop what is left over, so the sums here do the same. Reading the texture ourselves, not through the card's own
// smoothing, gives the same picture on every card.
layout(binding = 0) uniform sampler2D picture;

// The same numbers as in graphics.h
const uint TEXTURE = 1u, SHARP = 2u, CLAMP = 4u, EVEN_RED = 8u, SMOOTH = 1u << 18, SOFT = 1u << 19, MOD = 1u << 20;

ivec4 with_solid(vec4 colour, uint effects) {
    ivec4 value = ivec4(colour * 255.0 + 0.5);
    if ((effects & MOD) != 0u)
        value.a = min(value.a, 128);
    return value;
}

ivec4 dot_at(ivec2 at, uint effects) {
    ivec2 size = textureSize(picture, 0);
    at = (effects & CLAMP) != 0u ? clamp(at, ivec2(0), size - 1) : at - size * ivec2(floor(vec2(at) / vec2(size)));
    return with_solid(texelFetch(picture, at, 0), effects);
}

// With the card's own smoothing, from the copy that fits how small the texture is here. `at`: 0 to 1.
ivec4 smooth_colour_at(vec2 at, vec2 across, vec2 down, uint effects) { return with_solid(textureGrad(picture, at, across, down), effects); }

// Between two dots the PS2 goes in steps of 1/16.
ivec4 mixed(ivec4 a, ivec4 b, int part) { return (a * (16 - part) + b * part) >> 4; }

// A little is added because a place that should be whole can come out just below it. More than this moves places that belong below.
ivec4 picture_colour(vec2 at, uint effects) {
    at += 1.0 / 16384.0;
    if ((effects & SHARP) != 0u)
        return dot_at(ivec2(floor(at)), effects);
    ivec2 steps = ivec2(floor(at * 16.0)) - 8;
    ivec2 first = steps >> 4, part = steps & 15;
    ivec4 upper = mixed(dot_at(first, effects), dot_at(first + ivec2(1, 0), effects), part.x);
    ivec4 lower = mixed(dot_at(first + ivec2(0, 1), effects), dot_at(first + ivec2(1, 1), effects), part.x);
    return mixed(upper, lower, part.y);
}

// The dots around, the nearer the more. The reach grows with the picture, so a shadow's edge is as soft at every size.
ivec4 soft_colour(vec2 at) {
    const int DOTS = 32;
    const float TURN = 2.3999632, REACH = 3.5;                // TURN: each next dot goes round by the golden angle. REACH: in dots of the PS2's picture
    float reach = REACH * float(textureSize(picture, 0).y) / 448.0;
    vec4 sum = vec4(0.0);
    float whole = 0.0;
    for (int i = 0; i < DOTS; i++) {
        float away = sqrt((float(i) + 0.5) / float(DOTS)), weight = exp(-2.0 * away * away), angle = float(i) * TURN;
        sum += weight * vec4(dot_at(ivec2(floor(at + reach * away * vec2(cos(angle), sin(angle)))), CLAMP));
        whole += weight;
    }
    return ivec4(sum / whole + 0.5);
}

// The PS2 keeps the fraction that a colour has between two corners until the texture's is multiplied in: measured, because cutting it off first makes every layer
// of a room up to 1 too dark, and steam has many.
ivec4 times(ivec4 texture_colour, vec4 colour) { return min(ivec4(floor(vec4(texture_colour) * colour / 128.0)), 255); }

bool alpha_passes(int alpha, uint effects) {
    int level = int(effects >> 8 & 255u);
    switch (effects >> 4 & 7u) {
    case 0u: return false;
    case 1u: return alpha < level;
    case 2u: return alpha == level;
    case 3u: return alpha <= level;
    case 4u: return alpha > level;
    case 5u: return alpha != level;
    case 6u: return alpha >= level;
    }
    return true;
}

// For the blend: colours 0 to 1, and alpha with the PS2's 128 as 1. BlendSum of graphics.h says why the colour changes a little.
vec4 for_blend(ivec4 value, uint effects) {
    const float HALF = 0.5 - 1.0 / 512.0;        // a little less, so that a whole sum stays as it is
    float alpha = min(float(value.a) / 128.0, 1.0);
    vec3 colour = vec3(value.rgb);
    uint how = effects >> 16 & 3u;
    if (how == 2u)
        colour -= HALF;
    else if (how != 0u && alpha > 0.0)
        colour += (how == 1u ? -HALF : HALF) / alpha;
    return vec4(colour / 255.0, alpha);
}
