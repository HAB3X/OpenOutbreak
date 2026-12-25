#version 450
#extension GL_GOOGLE_include_directive : require
// The CRT filter (presentgl.cpp's CrtSource)

#include "present.glsl"

#define pictureSize u.pictureSize
#define viewSize u.viewSize
vec3 Sample(vec2 at)
{
    return texture(picture, at).rgb;
}
void main()
{
    vec2 texel = 1.0 / pictureSize;
    vec3 beam = Sample(place) * 0.5 + Sample(place - vec2(texel.x, 0.0)) * 0.25 + Sample(place + vec2(texel.x, 0.0)) * 0.25;
    float row = fract(place.y * pictureSize.y);
    float brightness = max(max(beam.r, beam.g), beam.b);
    float depth = mix(0.35, 0.12, brightness);
    float line = 1.0 - depth * pow(abs(row - 0.5) * 2.0, 2.0);
    float column = mod(floor(place.x * viewSize.x), 3.0);
    vec3 grille = viewSize.x >= pictureSize.x * 2.0 ? (column == 0.0 ? vec3(1.0, 0.94, 0.94)
                                                     : column == 1.0 ? vec3(0.94, 1.0, 0.94) : vec3(0.94, 0.94, 1.0))
                                                   : vec3(1.0);
    vec2 centred = place * 2.0 - 1.0;
    float vignette = 1.0 - 0.08 * dot(centred * centred, vec2(0.5, 0.5));
    colour = Finish(clamp(beam * line * grille * 1.12 * vignette, 0.0, 1.0));
}
