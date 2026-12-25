#version 450
// SMAA pass 3 (smaa_shaders.h's SmaaBlendGlsl): the picture blended by the weights (history: the weights)
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(set = 0, binding = 1) uniform sampler2D history;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 colour;

vec3 Fetch(ivec2 p)
{
    ivec2 size = textureSize(picture, 0);
    return texelFetch(picture, clamp(p, ivec2(0), size - 1), 0).rgb;
}
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 w = texelFetch(history, p, 0);
    float total = w.x + w.y + w.z + w.w;
    if (total > 1.0)
    {
        w /= total;
        total = 1.0;
    }
    vec3 c = Fetch(p) * (1.0 - total) + Fetch(p + ivec2(0, -1)) * w.x + Fetch(p + ivec2(0, 1)) * w.y +
             Fetch(p + ivec2(-1, 0)) * w.z + Fetch(p + ivec2(1, 0)) * w.w;
    colour = vec4(c, 1.0);
}
