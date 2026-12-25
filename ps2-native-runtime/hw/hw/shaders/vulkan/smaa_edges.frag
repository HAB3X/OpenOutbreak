#version 450
// SMAA pass 1 (smaa_shaders.h's SmaaEdgesGlsl): the picture's edges
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(set = 0, binding = 1) uniform sampler2D history;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 colour;

float Luma(ivec2 p)
{
    ivec2 size = textureSize(picture, 0);
    vec3 c = texelFetch(picture, clamp(p, ivec2(0), size - 1), 0).rgb;
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    float c = Luma(p);
    float l = Luma(p + ivec2(-1, 0)), t = Luma(p + ivec2(0, -1)), r = Luma(p + ivec2(1, 0)), b = Luma(p + ivec2(0, 1));
    float left = abs(c - l), top = abs(c - t);
    float biggest = max(max(left, top), max(abs(c - r), abs(c - b)));
    biggest = max(biggest, max(abs(l - Luma(p + ivec2(-2, 0))), abs(t - Luma(p + ivec2(0, -2)))));
    vec2 edges = vec2(left >= 0.1 && left * 2.0 >= biggest ? 1.0 : 0.0, top >= 0.1 && top * 2.0 >= biggest ? 1.0 : 0.0);
    colour = vec4(edges, 0.0, 1.0);
}
