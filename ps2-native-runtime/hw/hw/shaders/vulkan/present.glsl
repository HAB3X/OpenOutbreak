// What the window's three picture programs share (presentgl.cpp's FragmentCommon, in GLSL 450 for Vulkan): the picture and the
// frame before it (Reduce Flashing's history), the constants the presenter pushes, the colour filter (daltonization), the look
// (brightness, gamma, colour filter, the flash limit) and the sharp scaling's place. The maths is OpenGL's, line for line.

layout(set = 0, binding = 0) uniform sampler2D picture;
layout(set = 0, binding = 1) uniform sampler2D history;

// look: brightness, 1 / gamma, colour filter, flash step; scaling.x: 1 for the sharp scaling; texel: 1 / the picture's size in
// pixels; viewSize: the place the picture is drawn into, in pixels; pictureSize: the PS2's lines (the CRT filter's)
layout(push_constant) uniform Push
{
    vec4 look;
    vec4 scaling;
    vec2 texel;
    vec2 viewSize;
    vec2 pictureSize;
    vec2 pad;
} u;

layout(location = 0) in vec2 place;
layout(location = 0) out vec4 colour;
vec3 Daltonize(vec3 c, int kind)
{
    float l = 17.8824 * c.r + 43.5161 * c.g + 4.11935 * c.b;
    float m = 3.45565 * c.r + 27.1554 * c.g + 3.86714 * c.b;
    float s = 0.0299566 * c.r + 0.184309 * c.g + 1.46709 * c.b;
    if (kind == 1)
    {
        l = 2.02344 * m - 2.52581 * s;
    }
    else if (kind == 2)
    {
        m = 0.494207 * l + 1.24827 * s;
    }
    else
    {
        s = -0.395913 * l + 0.801109 * m;
    }
    vec3 seen = vec3(0.0809444479 * l - 0.130504409 * m + 0.116721066 * s,
                     -0.0102485335 * l + 0.0540193266 * m - 0.113614708 * s,
                     -0.000365296938 * l - 0.00412161469 * m + 0.693511405 * s);
    vec3 lost = c - seen;
    return c + vec3(0.0, 0.7 * lost.r + lost.g, 0.7 * lost.r + lost.b);
}
vec4 Finish(vec3 c)
{
    c = pow(max(c, 0.0), vec3(u.look.y)) * u.look.x;
    int kind = int(u.look.z + 0.5);
    if (kind > 0)
    {
        c = Daltonize(c, kind);
    }
    c = clamp(c, 0.0, 1.0);
    if (u.look.w < 1.0)
    {
        c = min(c, texelFetch(history, ivec2(gl_FragCoord.xy), 0).rgb + u.look.w);
    }
    return vec4(c, 1.0);
}
vec2 SharpPlace(vec2 at, vec2 size, vec2 view)
{
    vec2 texel = at * size;
    vec2 scale = max(floor(view / size), 1.0);
    vec2 range = 0.5 - 0.5 / scale;
    vec2 centre = fract(texel) - 0.5;
    vec2 f = (centre - clamp(centre, -range, range)) * scale + 0.5;
    return (floor(texel) + f) / size;
}
