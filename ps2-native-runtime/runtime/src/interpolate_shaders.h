// The shaders of in-between frames (the Display tab's "In-between frames") for the window's presenters: presentgl.cpp's GLSL programs
// and presentmetal.mm's Metal functions, the same passes in both. Our own code. With a display faster than the game's pictures (a
// 120 or 144 Hz screen, the game's 30 or 60 pictures a second) the window shows frames between two pictures A and B (A the one
// before): at phase 0 A, at phase 1 B. Between them each part of the picture is moved along its own motion:
//   1. Luma: each picture reduced to the PS2's own pixels, one number each (luma of the average of the pixels it was drawn with).
//   2. Vectors: the picture B in blocks of 8 by 8 of those pixels, each found in A by the smallest sum of differences (a coarse
//      search two pixels apart, then the neighbours of the best), at most Reach pixels away. A block whose best is not clearly
//      better than staying where it was keeps no motion, so the still parts (the HUD, the walls) stay still and noise makes none.
//   3. Frame: a pixel of the frame at phase p takes A where it came from, p of the block's motion back, and B where it will be, 1-p
//      ahead, mixed by p. Where no motion was found that is a plain cross-fade.
// The vectors are of the PS2's pixels in a texture of half floats (x, y): where B's block was in A, as A's position less B's.
#pragma once

namespace Ps2
{
// How far a block is looked for (the PS2's pixels), and the block's size
#define INTERPOLATE_REACH "12"

constexpr const char* InterpolateMetal = R"(
#include <metal_stdlib>
using namespace metal;

struct InterpolateVaryings
{
    float4 position [[position]];
};

struct InterpolateUniforms
{
    // The source pixels in each of the PS2's (the luma pass) and the frame's phase
    float scale;
    float phase;
};

vertex InterpolateVaryings InterpolateVertex(uint id [[vertex_id]])
{
    float2 corner = float2(float(id & 1), float(id >> 1));
    InterpolateVaryings out;
    out.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
    return out;
}

// 1. Luma of each of the PS2's pixels: the average of the source pixels it was drawn with
fragment float4 InterpolateLuma(InterpolateVaryings in [[stage_in]], texture2d<float> picture [[texture(0)]],
                                constant InterpolateUniforms& u [[buffer(0)]])
{
    int2 p = int2(in.position.xy);
    int s = max(int(u.scale + 0.5), 1);
    float sum = 0.0;
    for (int y = 0; y < s; y++)
    {
        for (int x = 0; x < s; x++)
        {
            int2 at = clamp(p * s + int2(x, y), int2(0), int2(picture.get_width() - 1, picture.get_height() - 1));
            sum += dot(picture.read(uint2(at)).rgb, float3(0.299, 0.587, 0.114));
        }
    }
    return float4(sum / float(s * s), 0.0, 0.0, 1.0);
}

constant int Reach = )" INTERPOLATE_REACH R"(;

float LumaAt(texture2d<float> luma, int2 p)
{
    return luma.read(uint2(clamp(p, int2(0), int2(luma.get_width() - 1, luma.get_height() - 1)))).r;
}

// The difference of the block at this corner of B with A's moved by v
float BlockDifference(texture2d<float> before, thread const float* block, int2 corner, int2 v)
{
    float sum = 0.0;
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            sum += abs(block[y * 8 + x] - LumaAt(before, corner + int2(x, y) + v));
        }
    }
    return sum;
}

// 2. The block's motion: where it was in A (A's position less B's)
fragment float4 InterpolateVectors(InterpolateVaryings in [[stage_in]], texture2d<float> before [[texture(0)]],
                                   texture2d<float> now [[texture(1)]])
{
    int2 corner = int2(in.position.xy) * 8;
    float block[64];
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            block[y * 8 + x] = LumaAt(now, corner + int2(x, y));
        }
    }
    const float still = BlockDifference(before, block, corner, int2(0));
    // (nothing differs: nothing moved)
    if (still < 0.5)
    {
        return float4(0.0);
    }
    float best = still;
    int2 found = int2(0);
    for (int y = -Reach; y <= Reach; y += 2)
    {
        for (int x = -Reach; x <= Reach; x += 2)
        {
            const float d = BlockDifference(before, block, corner, int2(x, y));
            if (d < best)
            {
                best = d;
                found = int2(x, y);
            }
        }
    }
    const int2 coarse = found;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            const int2 v = coarse + int2(x, y);
            if (max(abs(v.x), abs(v.y)) > Reach)
            {
                continue;
            }
            const float d = BlockDifference(before, block, corner, v);
            if (d < best)
            {
                best = d;
                found = v;
            }
        }
    }
    // Clearly better than staying, and a fair match (a mean difference of 0.1 or under)
    if (best > still * 0.7 || best > 6.4)
    {
        return float4(0.0);
    }
    return float4(float2(found), 0.0, 1.0);
}

// 3. The frame at the phase between A (`before`) and B (`now`). The motions tried at each pixel are its block's, its four
// neighbours' blocks' and none; the one under which A and B agree best at what the pixel shows is used (a block that took
// the motion of something moving beside it is not believed where the picture shows it wrong)
fragment float4 InterpolateFrame(InterpolateVaryings in [[stage_in]], texture2d<float> before [[texture(0)]],
                                 texture2d<float> now [[texture(1)]], texture2d<float> vectors [[texture(2)]],
                                 sampler smp [[sampler(0)]], constant InterpolateUniforms& u [[buffer(0)]])
{
    const float2 size = float2(now.get_width(), now.get_height());
    const float2 at = in.position.xy;
    const int2 last = int2(vectors.get_width() - 1, vectors.get_height() - 1);
    const int2 block = clamp(int2(at / (u.scale * 8.0)), int2(0), last);
    float3 a0 = before.sample(smp, at / size).rgb;
    float3 b0 = now.sample(smp, at / size).rgb;
    float3 bestA = a0, bestB = b0;
    // A move must agree clearly better than none to be used
    float bestError = dot(abs(a0 - b0), float3(1.0)) * 0.75 - 0.01;
    const int2 offsets[5] = {int2(0, 0), int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1)};
    for (int i = 0; i < 5; i++)
    {
        const float2 v = vectors.read(uint2(clamp(block + offsets[i], int2(0), last))).rg * u.scale;
        if (v.x == 0.0 && v.y == 0.0)
        {
            continue;
        }
        const float3 a = before.sample(smp, (at + v * u.phase) / size).rgb;
        const float3 b = now.sample(smp, (at - v * (1.0 - u.phase)) / size).rgb;
        const float error = dot(abs(a - b), float3(1.0));
        if (error < bestError)
        {
            bestError = error;
            bestA = a;
            bestB = b;
        }
    }
    return float4(mix(bestA, bestB, u.phase), 1.0);
}
)";

constexpr const char* InterpolateLumaGlsl = R"(
uniform float scale;
void main()
{
    ivec2 p = ivec2(gl_FragCoord.xy);
    int s = max(int(scale + 0.5), 1);
    ivec2 size = textureSize(picture, 0);
    float sum = 0.0;
    for (int y = 0; y < s; y++)
    {
        for (int x = 0; x < s; x++)
        {
            ivec2 at = clamp(p * s + ivec2(x, y), ivec2(0), size - 1);
            sum += dot(texelFetch(picture, at, 0).rgb, vec3(0.299, 0.587, 0.114));
        }
    }
    colour = vec4(sum / float(s * s), 0.0, 0.0, 1.0);
}
)";

// `picture` is A's luma, `history` B's
constexpr const char* InterpolateVectorsGlsl = R"(
const int Reach = )" INTERPOLATE_REACH R"(;
float block[64];
float LumaAt(sampler2D luma, ivec2 p)
{
    return texelFetch(luma, clamp(p, ivec2(0), textureSize(luma, 0) - 1), 0).r;
}
float BlockDifference(ivec2 corner, ivec2 v)
{
    float sum = 0.0;
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            sum += abs(block[y * 8 + x] - LumaAt(picture, corner + ivec2(x, y) + v));
        }
    }
    return sum;
}
void main()
{
    ivec2 corner = ivec2(gl_FragCoord.xy) * 8;
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            block[y * 8 + x] = LumaAt(history, corner + ivec2(x, y));
        }
    }
    float still = BlockDifference(corner, ivec2(0));
    if (still < 0.5)
    {
        colour = vec4(0.0);
        return;
    }
    float best = still;
    ivec2 found = ivec2(0);
    for (int y = -Reach; y <= Reach; y += 2)
    {
        for (int x = -Reach; x <= Reach; x += 2)
        {
            float d = BlockDifference(corner, ivec2(x, y));
            if (d < best)
            {
                best = d;
                found = ivec2(x, y);
            }
        }
    }
    ivec2 coarse = found;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
        {
            ivec2 v = coarse + ivec2(x, y);
            if (max(abs(v.x), abs(v.y)) > Reach)
            {
                continue;
            }
            float d = BlockDifference(corner, v);
            if (d < best)
            {
                best = d;
                found = v;
            }
        }
    }
    if (best > still * 0.7 || best > 6.4)
    {
        colour = vec4(0.0);
        return;
    }
    colour = vec4(vec2(found), 0.0, 1.0);
}
)";

// `picture` is A, `history` B; the vectors are the third sampler
constexpr const char* InterpolateFrameGlsl = R"(
uniform sampler2D vectors;
uniform float scale;
uniform float phase;
void main()
{
    vec2 size = vec2(textureSize(history, 0));
    vec2 at = gl_FragCoord.xy;
    ivec2 last = textureSize(vectors, 0) - 1;
    ivec2 block = clamp(ivec2(at / (scale * 8.0)), ivec2(0), last);
    vec3 a0 = texture(picture, at / size).rgb;
    vec3 b0 = texture(history, at / size).rgb;
    vec3 bestA = a0, bestB = b0;
    float bestError = dot(abs(a0 - b0), vec3(1.0)) * 0.75 - 0.01;
    ivec2 offsets[5] = ivec2[5](ivec2(0, 0), ivec2(-1, 0), ivec2(1, 0), ivec2(0, -1), ivec2(0, 1));
    for (int i = 0; i < 5; i++)
    {
        vec2 v = texelFetch(vectors, clamp(block + offsets[i], ivec2(0), last), 0).rg * scale;
        if (v.x == 0.0 && v.y == 0.0)
        {
            continue;
        }
        vec3 a = texture(picture, (at + v * phase) / size).rgb;
        vec3 b = texture(history, (at - v * (1.0 - phase)) / size).rgb;
        float error = dot(abs(a - b), vec3(1.0));
        if (error < bestError)
        {
            bestError = error;
            bestA = a;
            bestB = b;
        }
    }
    colour = vec4(mix(bestA, bestB, phase), 1.0);
}
)";

// A picture copied pixel for pixel (OpenGL's copy of the picture before)
constexpr const char* InterpolateCopyGlsl = R"(
void main()
{
    colour = texelFetch(picture, ivec2(gl_FragCoord.xy), 0);
}
)";
}
