// A brightness from 0 to 1 in two parts of a colour, because one would only know 256 steps of it. What the card mixes from two codes is the code of the mix.
vec4 light_code(float light) {
    float whole = floor(light * 255.0);
    return vec4(whole / 255.0, light * 255.0 - whole, 0.0, 1.0);
}
float light_of(vec4 code) { return code.r + code.g / 255.0; }
