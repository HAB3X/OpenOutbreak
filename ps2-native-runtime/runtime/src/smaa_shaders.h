// The shaders of SMAA (subpixel morphological anti-aliasing) for the window's presenters: presentgl.cpp's GLSL programs and
// presentmetal.mm's Metal functions, the same three passes in both. This is our own code written from the method (Jimenez et al.,
// "SMAA: Enhanced Subpixel Morphological Antialiasing", 2012): it needs no lookup textures because the area a slanted edge covers
// in a pixel is worked out directly. The picture's pixels in, the picture's pixels out:
//   1. Edges: a pixel has a left edge and a top edge where its luma differs from that neighbour's by at least a tenth and by at
//      least half the biggest difference around it (the local contrast adaptation that keeps textures from being taken as edges).
//   2. Weights: each edge line is followed along the picture to where it ends, at most Reach pixels each way. What stands at an end
//      says which shape the line is (nothing, one end bent up or down: an L, both ends bent the same way: a U, opposite ways: a Z),
//      the line is replaced by the slanted one that shape makes, and the area that slanted line puts into each pixel is how much
//      of its neighbour across the line the pixel takes. Four weights a pixel: top, bottom, left, right.
//   3. Blend: each pixel is its own colour and its neighbours' by those weights.
// (Diagonal patterns, which the full method also has, are not done: staircases at 45 degrees are found as short lines.)
#pragma once

namespace Ps2
{
// How far along an edge line the search goes each way (pixels)
#define SMAA_REACH "24"

// GLSL for presentgl.cpp's Program(): after its common part (the samplers `picture` and `history`, the output `colour`)
constexpr const char* SmaaEdgesGlsl = R"(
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
)";

constexpr const char* SmaaWeightsGlsl = R"(
const int Reach = )" SMAA_REACH R"(;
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
)";

// pass 3: `picture` the picture, `history` the weights
constexpr const char* SmaaBlendGlsl = R"(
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
)";

// The same in Metal's language, a library of its own (SmaaVertex draws a strip of 4 over the target)
constexpr const char* SmaaMetal = R"(
#include <metal_stdlib>
using namespace metal;

struct SmaaVaryings
{
    float4 position [[position]];
};

vertex SmaaVaryings SmaaVertex(uint id [[vertex_id]])
{
    float2 corner = float2(float(id & 1), float(id >> 1));
    SmaaVaryings out;
    out.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
    return out;
}

float SmaaLuma(texture2d<float> picture, int2 p)
{
    int2 size = int2(picture.get_width(), picture.get_height());
    return dot(picture.read(uint2(clamp(p, int2(0), size - 1))).rgb, float3(0.2126, 0.7152, 0.0722));
}

fragment float4 SmaaEdges(SmaaVaryings in [[stage_in]], texture2d<float> picture [[texture(0)]])
{
    int2 p = int2(in.position.xy);
    float c = SmaaLuma(picture, p);
    float l = SmaaLuma(picture, p + int2(-1, 0)), t = SmaaLuma(picture, p + int2(0, -1));
    float r = SmaaLuma(picture, p + int2(1, 0)), b = SmaaLuma(picture, p + int2(0, 1));
    float left = abs(c - l), top = abs(c - t);
    float biggest = max(max(left, top), max(abs(c - r), abs(c - b)));
    biggest = max(biggest, max(abs(l - SmaaLuma(picture, p + int2(-2, 0))), abs(t - SmaaLuma(picture, p + int2(0, -2)))));
    float2 edges = float2(left >= 0.1 && left * 2.0 >= biggest ? 1.0 : 0.0, top >= 0.1 && top * 2.0 >= biggest ? 1.0 : 0.0);
    return float4(edges, 0.0, 1.0);
}

constant int Reach = )" SMAA_REACH R"(;

float SmaaEdge(texture2d<float> edges, int2 p, int channel)
{
    if (p.x < 0 || p.y < 0 || p.x >= int(edges.get_width()) || p.y >= int(edges.get_height()))
    {
        return 0.0;
    }
    return edges.read(uint2(p))[channel];
}

float SmaaPositive(float x0, float x1, float y0, float y1)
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

float2 SmaaPiece(float k, float xa, float xb, float ya, float yb)
{
    float lo = max(k, xa), hi = min(k + 1.0, xb);
    if (hi <= lo)
    {
        return float2(0.0);
    }
    float y0 = mix(ya, yb, (lo - xa) / (xb - xa)), y1 = mix(ya, yb, (hi - xa) / (xb - xa));
    return float2(SmaaPositive(lo, hi, y0, y1), SmaaPositive(lo, hi, -y0, -y1));
}

float SmaaEnd(texture2d<float> edges, int2 q, int2 across, int crossing)
{
    bool own = SmaaEdge(edges, q, crossing) > 0.5, other = SmaaEdge(edges, q - across, crossing) > 0.5;
    if (own == other)
    {
        return 0.0;
    }
    bool goesOn = own ? SmaaEdge(edges, q + across, crossing) > 0.5 : SmaaEdge(edges, q - across * 2, crossing) > 0.5;
    return (own ? 0.5 : -0.5) * (goesOn ? 0.25 : 1.0);
}

float2 SmaaLine(texture2d<float> edges, int2 p, bool vertical)
{
    int lineChannel = vertical ? 0 : 1, crossing = vertical ? 1 : 0;
    int2 along = vertical ? int2(0, 1) : int2(1, 0), across = vertical ? int2(1, 0) : int2(0, 1);
    if (SmaaEdge(edges, p, lineChannel) < 0.5)
    {
        return float2(0.0);
    }
    int before = 0, after = 0;
    for (int i = 0; i < Reach; i++)
    {
        int2 q = p - along * before;
        if (SmaaEdge(edges, q, crossing) > 0.5 || SmaaEdge(edges, q - across, crossing) > 0.5 || SmaaEdge(edges, q - along, lineChannel) < 0.5)
        {
            break;
        }
        before++;
    }
    for (int i = 0; i < Reach; i++)
    {
        int2 q = p + along * after;
        if (SmaaEdge(edges, q + along, crossing) > 0.5 || SmaaEdge(edges, q + along - across, crossing) > 0.5 ||
            SmaaEdge(edges, q + along, lineChannel) < 0.5)
        {
            break;
        }
        after++;
    }
    float a = SmaaEnd(edges, p - along * before, across, crossing);
    float b = SmaaEnd(edges, p + along * (after + 1), across, crossing);
    float span = float(before + after + 1);
    float k = float(before);
    if (a * b > 0.0)
    {
        return SmaaPiece(k, 0.0, span * 0.5, a, 0.0) + SmaaPiece(k, span * 0.5, span, 0.0, b);
    }
    return SmaaPiece(k, 0.0, span, a, b);
}

fragment float4 SmaaWeights(SmaaVaryings in [[stage_in]], texture2d<float> edges [[texture(0)]])
{
    int2 p = int2(in.position.xy);
    float4 weights = float4(0.0);
    float2 here = edges.read(uint2(p)).rg;
    if (here.y > 0.5)
    {
        weights.x = SmaaLine(edges, p, false).x;
    }
    if (SmaaEdge(edges, p + int2(0, 1), 1) > 0.5)
    {
        weights.y = SmaaLine(edges, p + int2(0, 1), false).y;
    }
    if (here.x > 0.5)
    {
        weights.z = SmaaLine(edges, p, true).x;
    }
    if (SmaaEdge(edges, p + int2(1, 0), 0) > 0.5)
    {
        weights.w = SmaaLine(edges, p + int2(1, 0), true).y;
    }
    return weights;
}

float3 SmaaFetch(texture2d<float> picture, int2 p)
{
    int2 size = int2(picture.get_width(), picture.get_height());
    return picture.read(uint2(clamp(p, int2(0), size - 1))).rgb;
}

fragment float4 SmaaBlend(SmaaVaryings in [[stage_in]], texture2d<float> picture [[texture(0)]], texture2d<float> weights [[texture(1)]])
{
    int2 p = int2(in.position.xy);
    float4 w = weights.read(uint2(p));
    float total = w.x + w.y + w.z + w.w;
    if (total > 1.0)
    {
        w /= total;
        total = 1.0;
    }
    float3 c = SmaaFetch(picture, p) * (1.0 - total) + SmaaFetch(picture, p + int2(0, -1)) * w.x +
               SmaaFetch(picture, p + int2(0, 1)) * w.y + SmaaFetch(picture, p + int2(-1, 0)) * w.z +
               SmaaFetch(picture, p + int2(1, 0)) * w.w;
    return float4(c, 1.0);
}
)";
}
