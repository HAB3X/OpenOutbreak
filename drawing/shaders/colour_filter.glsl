// Helps eyes for which two colours look alike. First what such eyes see of the colour: the matrices of Machado, Oliveira and Fernandes (2009) for a kind of cone
// that is missing. What is lost on the way is then added to the parts that they do see. Greys lose nothing, so they stay as they are.
const mat3 SEEN_WITHOUT_RED = mat3(0.152286, 0.114503, -0.003882, 1.052583, 0.786281, -0.048116, -0.204868, 0.099216, 1.051998);
const mat3 SEEN_WITHOUT_GREEN = mat3(0.367322, 0.280085, -0.011820, 0.860646, 0.672501, 0.042940, -0.227968, 0.047413, 0.968881);
const mat3 SEEN_WITHOUT_BLUE = mat3(1.255528, -0.078411, 0.004733, -0.076749, 0.930809, 0.691367, -0.178779, 0.147602, 0.303900);

vec3 to_light(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }
vec3 from_light(vec3 c) { return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c)); }

// `kind` as ColourFilter of seeing.h
vec3 colour_filtered(vec3 colour, int kind, float strength) {
    vec3 light = to_light(colour);
    vec3 lost = light - (kind == 1 ? SEEN_WITHOUT_RED : kind == 2 ? SEEN_WITHOUT_GREEN : SEEN_WITHOUT_BLUE) * light;
    vec3 moved = kind == 3 ? vec3(lost.r + 0.7 * lost.b, lost.g + 0.7 * lost.b, 0.0) : vec3(0.0, lost.g + 0.7 * lost.r, lost.b + 0.7 * lost.r);
    return from_light(clamp(light + moved * strength, 0.0, 1.0));
}
