#version 450
// SMAA pass 2 (smaa_shaders.h's SmaaWeightsGlsl): the weights of the edges
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(set = 0, binding = 1) uniform sampler2D history;
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 colour;

const int Reach = 24;
ivec2 size;
// Edge `channel` (0 the pixel's left edge, 1 its top edge) of a pixel; none outside the picture
float Edge(ivec2 p, int channel)
{
    if (p.x < 0 || p.y < 0 || p.x >= size.x || p.y >= size.y)
    {
        return 0.0;
    }
    return texelFetch(picture, p, 0)[channel];
}
// The area of max(y, 0) over x0..x1 where y runs straight from y0 to y1
float Positive(float x0, float x1, float y0, float y1)
{
    float w = x1 - x0;
    if (y0 >= 0.0 && y1 >= 0.0)
    {
        return 0.5 * (y0 + y1) * w;
    }
    if (y0 <= 0.0 && y1 <= 0.0)
    {
        return 0.0;
    }
    float high = max(y0, y1), low = min(y0, y1);
    return 0.5 * w * high * high / (high - low);
}
// What a straight piece of the slanted line (x from xa to xb, its height from ya to yb) puts into the pixel k..k+1: the area on
// the pixel's own side of the line (x) and on its neighbour's (y)
vec2 Piece(float k, float xa, float xb, float ya, float yb)
{
    float lo = max(k, xa), hi = min(k + 1.0, xb);
    if (hi <= lo)
    {
        return vec2(0.0);
    }
    float y0 = mix(ya, yb, (lo - xa) / (xb - xa)), y1 = mix(ya, yb, (hi - xa) / (xb - xa));
    return vec2(Positive(lo, hi, y0, y1), Positive(lo, hi, -y0, -y1));
}
// An end of an edge line: the crossing edge that ends it at the boundary before pixel q along the line, as the height the slanted
// line has there: -0.5 when it goes to the pixel's neighbour's side, 0.5 on the pixel's own side, 0 none or both
float End(ivec2 q, ivec2 across, int crossing)
{
    bool own = Edge(q, crossing) > 0.5, other = Edge(q - across, crossing) > 0.5;
    if (own == other)
    {
        return 0.0;
    }
    // A crossing edge that goes on past its first pixel is a corner (a rectangle's), not a step: kept sharper
    bool goesOn = own ? Edge(q + across, crossing) > 0.5 : Edge(q - across * 2, crossing) > 0.5;
    return (own ? 0.5 : -0.5) * (goesOn ? 0.25 : 1.0);
}
// The edge line along the boundary before pixel p (the top edge of p, or its left edge when vertical): what its slanted line puts
// into p's cell (x: p's colour is partly its neighbour's across the line) and into the neighbour's cell (y: the neighbour's
// colour is partly p's)
vec2 Line(ivec2 p, bool vertical)
{
    int lineChannel = vertical ? 0 : 1, crossing = vertical ? 1 : 0;
    ivec2 along = vertical ? ivec2(0, 1) : ivec2(1, 0), across = vertical ? ivec2(1, 0) : ivec2(0, 1);
    if (Edge(p, lineChannel) < 0.5)
    {
        return vec2(0.0);
    }
    int before = 0, after = 0;
    for (int i = 0; i < Reach; i++)
    {
        ivec2 q = p - along * before;
        if (Edge(q, crossing) > 0.5 || Edge(q - across, crossing) > 0.5 || Edge(q - along, lineChannel) < 0.5)
        {
            break;
        }
        before++;
    }
    for (int i = 0; i < Reach; i++)
    {
        ivec2 q = p + along * after;
        if (Edge(q + along, crossing) > 0.5 || Edge(q + along - across, crossing) > 0.5 || Edge(q + along, lineChannel) < 0.5)
        {
            break;
        }
        after++;
    }
    float a = End(p - along * before, across, crossing);
    float b = End(p + along * (after + 1), across, crossing);
    float span = float(before + after + 1);
    float k = float(before);
    if (a * b > 0.0)
    {
        // A U: two Ls meeting in the middle
        return Piece(k, 0.0, span * 0.5, a, 0.0) + Piece(k, span * 0.5, span, 0.0, b);
    }
    return Piece(k, 0.0, span, a, b);
}
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    size = textureSize(picture, 0);
    vec4 weights = vec4(0.0);
    vec2 here = texelFetch(picture, p, 0).rg;
    vec2 below = Edge(p + ivec2(0, 1), 1) > 0.5 ? vec2(1.0) : vec2(0.0);
    vec2 right = Edge(p + ivec2(1, 0), 0) > 0.5 ? vec2(1.0) : vec2(0.0);
    if (here.y > 0.5)
    {
        weights.x = Line(p, false).x;
    }
    if (below.x > 0.5)
    {
        weights.y = Line(p + ivec2(0, 1), false).y;
    }
    if (here.x > 0.5)
    {
        weights.z = Line(p, true).x;
    }
    if (right.x > 0.5)
    {
        weights.w = Line(p + ivec2(1, 0), true).y;
    }
    colour = weights;
}
