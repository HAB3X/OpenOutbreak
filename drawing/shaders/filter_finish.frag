// The last work on the finished picture: drawing/finish.c.
#version 440
#extension GL_GOOGLE_include_directive : require
layout(binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 result;
layout(std140, set = 1, binding = 0) uniform Constants {
    vec4 size;                               // 1 / width, 1 / height, width, height
    vec4 colours;                            // contrast, saturation, the power for gamma, sharpening
    vec4 filtered;                           // which colours, how strongly
    vec4 television;                         // its lines, how round it is across and down
};
#include "colour_filter.glsl"

const float DARK_TONE = 0.22;                // contrast leaves this as it is. The game is dark: round a medium grey its corners would sink into black
const float LINES = 224.0;                   // that a television draws at once: every second one of the PS2's 448

// Which place of the picture is seen here on a round screen. finish_place in finish.c does the same for the mouse.
vec2 on_the_screen(vec2 at) {
    vec2 from_middle = at * 2.0 - 1.0;
    return (from_middle * (1.0 + television.yz * from_middle.yx * from_middle.yx) + 1.0) / 2.0;
}

// Brighter where a dot is brighter than those around it, and darker where darker, but never beyond the brightest and the darkest of them: no light edges.
vec3 sharpened(vec2 at, vec3 colour) {
    vec3 up = textureLod(picture, at - vec2(0.0, size.y), 0.0).rgb, down = textureLod(picture, at + vec2(0.0, size.y), 0.0).rgb;
    vec3 left = textureLod(picture, at - vec2(size.x, 0.0), 0.0).rgb, right = textureLod(picture, at + vec2(size.x, 0.0), 0.0).rgb;
    vec3 least = min(colour, min(min(up, down), min(left, right))), most = max(colour, max(max(up, down), max(left, right)));
    return clamp(colour + (colour - (up + down + left + right) / 4.0) * colours.w * 2.0, least, most);
}

void main() {
    vec2 at = on_the_screen(place);
    vec3 colour = textureLod(picture, at, 0.0).rgb;
    if (colours.w > 0.0)
        colour = sharpened(at, colour);
    if (colours.x != 1.0)
        colour = DARK_TONE * pow(colour / DARK_TONE, vec3(colours.x));
    if (colours.y != 1.0)
        colour = mix(vec3(dot(colour, vec3(0.299, 0.587, 0.114))), colour, colours.y);
    colour = clamp(colour, 0.0, 1.0);
    if (colours.z != 1.0)
        colour = pow(colour, vec3(colours.z));
    if (filtered.x > 0.5)
        colour = colour_filtered(colour, int(filtered.x + 0.5), filtered.y);
    if (television.x > 0.5) {
        // Bright lines are broader than dark ones. In a picture too small for lines they fade away, or they would make patterns.
        float bright = dot(colour, vec3(0.299, 0.587, 0.114)), between = 0.5 - 0.5 * cos(at.y * LINES * 6.2831853);
        float seen = clamp(size.w / LINES / 2.0 - 0.5, 0.0, 1.0);
        colour *= (1.0 - 0.55 * seen * (1.0 - 0.6 * bright) * (1.0 - between)) * (1.0 + 0.3 * seen);         // as bright on average as without lines
    }
    bool outside = any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0)));
    result = vec4(outside ? vec3(0.0) : colour, 1.0);
}
