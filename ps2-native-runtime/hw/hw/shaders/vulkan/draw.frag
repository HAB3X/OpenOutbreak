#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_samplerless_texture_functions : require
#ifndef BLEND
#error "BLEND (0 interlock, 1 feedback, 2 copy, 3 attachment) is not defined"
#endif
#ifndef HAS_DEPTH
#define HAS_DEPTH 1
#endif
#if BLEND == 0
#extension GL_ARB_fragment_shader_interlock : require
#endif
// The draw's fragment shader: the software GS's pixel pipeline (ShadePixel in gs/gsdraw.cpp) as the Metal device's fragment shader
// has it (metalshaders.h, DrawFragment), on the target's own pixel. Metal reads the pixel it draws as a colour attachment input.
// Here it is made in four ways, one for each blending path (vulkanblend.h), the one the build's name says (CMake compiles each):
//   BLEND 0 (interlock): the colour and the depth target are storage images, read and written inside the pixel interlock's critical
//           section (fragmentShaderPixelInterlock, ordered): the pixels' reads and writes happen in primitive order, one invocation
//           at a time for each pixel
//   BLEND 1 (feedback): the same storage images with no interlock: HwGs cuts the batch where two primitives overlap, so no two
//           fragments of one draw touch a pixel
//   BLEND 2 (copy): the same cut, and the destination is read from a copy of the targets taken before the draw (a sampled image);
//           the targets are written as storage images
//   BLEND 3 (attachment): the targets are colour attachments (location 0 colour, 1 depth, which HAS_DEPTH 0 leaves out) that the
//           shader reads as input attachments; the pipeline asks for the accesses in rasterization order
// Everything that doesn't depend on the target's pixel (the texture, the alpha test, fog) is worked out before the part that reads
// and writes it (Resolve): the depth test, the destination alpha test and the blend.
//
// The texture function, TCC, the alpha test with AFAIL, fog, the depth test on the GS's 32 bit integer depth (in an R32 uint
// target), the destination alpha test, the blend, dithering, the clamp or wrap, FBA and the frame mask. A discard, or a return
// from Resolve, writes nothing.

#include "draw.glsl"

#if BLEND == 0
layout(pixel_interlock_ordered) in;
#endif

layout(set = 0, binding = 2) uniform texture2D tex;
layout(set = 0, binding = 3) uniform sampler smp;
layout(set = 0, binding = 4) uniform utexture2D depthCopy;
#if BLEND == 3
layout(input_attachment_index = 0, set = 0, binding = 5) uniform subpassInput colourIn;
layout(location = 0) out vec4 outColour;
#if HAS_DEPTH
layout(input_attachment_index = 1, set = 0, binding = 6) uniform usubpassInput depthIn;
layout(location = 1) out uint outDepth;
#endif
#else
layout(set = 0, binding = 5, rgba8) uniform coherent image2D colourTarget;
layout(set = 0, binding = 6, r32ui) uniform coherent uimage2D depthTarget;
#endif
#if BLEND == 2
layout(set = 0, binding = 7) uniform texture2D colourCopy;
#endif

// The destination pixel's colour and depth, and the writes (one place for the four ways)
#if BLEND == 3
vec4 LoadColour(ivec2 at) { return subpassLoad(colourIn); }
void StoreColour(ivec2 at, vec4 value) { outColour = value; }
#if HAS_DEPTH
uint LoadDepth(ivec2 at) { return subpassLoad(depthIn).r; }
void StoreDepth(ivec2 at, uint value) { outDepth = value; }
#else
uint LoadDepth(ivec2 at) { return 0u; }
void StoreDepth(ivec2 at, uint value) {}
#endif
#elif BLEND == 2
vec4 LoadColour(ivec2 at) { return texelFetch(colourCopy, at, 0); }
uint LoadDepth(ivec2 at) { return texelFetch(depthCopy, at, 0).r; }
void StoreColour(ivec2 at, vec4 value) { imageStore(colourTarget, at, value); }
void StoreDepth(ivec2 at, uint value) { imageStore(depthTarget, at, uvec4(value, 0u, 0u, 0u)); }
#else
vec4 LoadColour(ivec2 at) { return imageLoad(colourTarget, at); }
uint LoadDepth(ivec2 at) { return imageLoad(depthTarget, at).r; }
void StoreColour(ivec2 at, vec4 value) { imageStore(colourTarget, at, value); }
void StoreDepth(ivec2 at, uint value) { imageStore(depthTarget, at, uvec4(value, 0u, 0u, 0u)); }
#endif

layout(location = 0) noperspective in vec4 inColour;
layout(location = 1) noperspective in vec3 inStq;
layout(location = 2) noperspective in float inFog;
layout(location = 3) noperspective in float inDepth;
layout(location = 4) flat in uint inZFlat;
layout(location = 5) flat in uint inZIsFlat;

// What the critical section needs from the rest: the source's colour, the depth, and what the draw writes
uint gR;
uint gG;
uint gB;
uint gA;
uint gZ;
bool gWriteFrame;
bool gWriteDepth;
uint gAlphaMask;

// A texel of a level (a texel outside the texture is 0, as Metal's reads are)
vec4 Fetch(ivec2 p, int level)
{
    if (level < 0 || level >= textureQueryLevels(tex))
    {
        return vec4(0.0);
    }
    const ivec2 size = textureSize(tex, level);
    if (p.x < 0 || p.y < 0 || p.x >= size.x || p.y >= size.y)
    {
        return vec4(0.0);
    }
    return texelFetch(tex, p, level);
}

// A texel coordinate wrapped by CLAMP's mode as the software GS wraps it (its region modes kept inside the level)
int RegionWrap(int c, int mode, int size, int low, int high)
{
    return mode == 0 ? (c & (size - 1)) : mode == 1 ? clamp(c, 0, size - 1)
                                       : mode == 2 ? min(c < low ? low : high < c ? high : c, size - 1)
                                                   : min((c & low) | high, size - 1);
}

// A sample of the texture (n samples a texel across and down): its texel wrapped, a clamped texel's samples clamped to its edge's,
// as the software GS reads a shadow
vec4 RegionTexel(ivec2 at)
{
    const int n = u.regionMode.w;
    const ivec2 texel = ivec2(floor(vec2(at) / float(n)));
    ivec2 within = at - texel * n;
    const ivec2 size = ivec2(u.texSizeX, u.texSizeY);
    const ivec2 wrapped = ivec2(RegionWrap(texel.x, u.regionMode.x, size.x, u.regionBounds.x, u.regionBounds.y),
                                RegionWrap(texel.y, u.regionMode.y, size.y, u.regionBounds.z, u.regionBounds.w));
    if ((u.regionMode.x == 1 || u.regionMode.x == 2) && wrapped.x != texel.x)
    {
        within.x = texel.x < wrapped.x ? 0 : n - 1;
    }
    if ((u.regionMode.y == 1 || u.regionMode.y == 2) && wrapped.y != texel.y)
    {
        within.y = texel.y < wrapped.y ? 0 : n - 1;
    }
    return floor(Fetch(wrapped * n + within, 0) * 255.0 + 0.5);
}

// The GS's bilinear step: a + (b - a) * f >> 4
vec4 Lerp4(vec4 a, vec4 b, float f)
{
    return a + floor((b - a) * f / 16.0);
}

// The texture read as the GS reads it with a region clamp or repeat: the sample at the coordinates, or the four round them (half
// a sample off) weighted by 4 bit fractions, each wrapped on its own
vec4 RegionSample(vec2 uv)
{
    const vec2 at = uv * float(u.regionMode.w);
    if (u.regionMode.z == 0)
    {
        return RegionTexel(ivec2(floor(at)));
    }
    const ivec2 sixteenths = ivec2(floor((at - 0.5) * 16.0));
    const ivec2 i = sixteenths >> 4;
    const vec2 f = vec2(sixteenths & 15);
    const vec4 top = Lerp4(RegionTexel(i), RegionTexel(i + ivec2(1, 0)), f.x);
    const vec4 bottom = Lerp4(RegionTexel(i + ivec2(0, 1)), RegionTexel(i + ivec2(1, 1)), f.x);
    return Lerp4(top, bottom, f.y);
}

// A sample of a level as the software GS reads it (gsdraw.cpp's ShadowTexel: n samples a texel, a clamped texel's samples clamped
// to its edge's)
vec4 GsTexel(ivec2 at, int level)
{
    const int n = u.regionMode.w;
    const ivec2 size = max(ivec2(u.texSizeX, u.texSizeY) >> level, ivec2(1));
    const ivec4 bounds = u.regionBounds >> level;
    const ivec2 texel = ivec2(floor(vec2(at) / float(n)));
    ivec2 within = at - texel * n;
    const ivec2 wrapped = ivec2(RegionWrap(texel.x, u.regionMode.x, size.x, bounds.x, bounds.y),
                                RegionWrap(texel.y, u.regionMode.y, size.y, bounds.z, bounds.w));
    if ((u.regionMode.x == 1 || u.regionMode.x == 2) && wrapped.x != texel.x)
    {
        within.x = texel.x < wrapped.x ? 0 : n - 1;
    }
    if ((u.regionMode.y == 1 || u.regionMode.y == 2) && wrapped.y != texel.y)
    {
        within.y = texel.y < wrapped.y ? 0 : n - 1;
    }
    return floor(Fetch(wrapped * n + within, level) * 255.0 + 0.5);
}

// A level read at texel coordinates (SampleLevel): the nearest texel, or the four round the point half a texel back weighted by 4
// bit fractions; a target at a higher scale read unfiltered at each texel's first sample (the GS's sample point)
vec4 GsLevel(vec2 uv, int level, bool linear)
{
    const vec2 texels = uv / float(1u << level);
    vec2 at = texels * float(u.regionMode.w);
    if (!linear)
    {
        if (u.texSnap > 0.0)
        {
            at = floor(texels) * float(u.regionMode.w);
        }
        return GsTexel(ivec2(floor(at)), level);
    }
    const ivec2 sixteenths = ivec2(floor((at - 0.5) * 16.0));
    const ivec2 i = sixteenths >> 4;
    const vec2 f = vec2(sixteenths & 15);
    const vec4 top = Lerp4(GsTexel(i, level), GsTexel(i + ivec2(1, 0), level), f.x);
    const vec4 bottom = Lerp4(GsTexel(i + ivec2(0, 1), level), GsTexel(i + ivec2(1, 1), level), f.x);
    return Lerp4(top, bottom, f.y);
}

// The texture's colour as the GS works it out (SampleTexture): the level of detail picks the magnification filter (LOD <= 0) or
// MMIN's, and with mipmaps the level (rounded, or the two round it blended by the fraction)
vec4 GsSample(vec2 uv, float q)
{
    if (u.mxl == 0u)
    {
        return GsLevel(uv, 0, u.magLinear != 0u);
    }
    const float lod = u.lodConst != 0u ? u.lodK : -log2(abs(q)) * u.lodL + u.lodK;
    if (lod <= 0.0 || u.levelCount == 1u)
    {
        return GsLevel(uv, 0, lod <= 0.0 ? u.magLinear != 0u : (u.mmin & 1u) != 0u);
    }
    const bool linear = u.mmin >= 4u;
    const float maxLevel = float(u.levelCount - 1u);
    if ((u.mmin & 1u) == 0u)
    {
        return GsLevel(uv, int(min(floor(lod + 0.5), maxLevel)), linear);
    }
    const float clamped = min(lod, maxLevel);
    const int level = int(floor(clamped));
    const float fraction = float(uint((clamped - float(level)) * 16.0) & 15u);
    const vec4 c0 = GsLevel(uv, level, linear);
    if (uint(level) + 1u >= u.levelCount || fraction == 0.0)
    {
        return c0;
    }
    return Lerp4(c0, GsLevel(uv, level + 1, linear), fraction);
}

uint Pick(uint select, uint source, uint destination)
{
    return select == 0u ? source : select == 1u ? destination : 0u;
}

// The part that reads and writes the target's pixel: the depth test, the destination alpha test, the blend, the frame mask
void Resolve()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);

#if BLEND == 3
    // An attachment the shader doesn't write is undefined: every way out of here leaves the pixel as it was unless it writes it
    outColour = LoadColour(at);
#if HAS_DEPTH
    outDepth = LoadDepth(at);
#endif
#endif

    // The depth test
    uint storedDepth = 0u;
    if (u.depthKind != 0u)
    {
        storedDepth = LoadDepth(at);
        const uint zd = u.depthKind == 2u ? storedDepth & 0xFFFFFFu : u.depthKind == 3u ? storedDepth & 0xFFFFu : storedDepth;
        if (u.nativeZtst == 0u && ((u.ztst == 2u && gZ < zd) || (u.ztst == 3u && gZ <= zd)))
        {
            return;
        }
    }

    // The destination: the target's bytes (a 16 bit frame's channels as their 5 bits shifted up, its alpha bit 0x80)
    const vec4 destination = LoadColour(at);
    const uvec4 d = uvec4(destination * 255.0 + 0.5);
    const uint fd = d.r | d.g << 8 | d.b << 16 | d.a << 24;
    const uint fd16 = (d.r >> 3) | (d.g >> 3) << 5 | (d.b >> 3) << 10 | (d.a >= 0x80u ? 0x8000u : 0u);
    if (u.date != 0u)
    {
        const uint bit = u.frameKind == 2u ? (fd16 >> 15) & 1u : fd >> 31;
        if (bit != u.datm)
        {
            return;
        }
    }

    if (gWriteDepth && u.depthKind != 0u)
    {
        const uint z = u.depthKind == 2u ? (storedDepth & 0xFF000000u) | (gZ & 0xFFFFFFu) : u.depthKind == 3u ? (gZ & 0xFFFFu) : gZ;
        StoreDepth(at, z);
    }
    if (!gWriteFrame)
    {
        return;
    }

    const uint dr = d.r;
    const uint dg = d.g;
    const uint db = d.b;
    const uint da = u.frameKind == 1u ? 0x80u : d.a;

    // The blend: ((A - B) * C >> 7) + D on each colour channel; PABE blends only pixels whose alpha's top bit is set
    int sr = int(gR);
    int sg = int(gG);
    int sb = int(gB);
    if (u.blend != 0u && !(u.pabe != 0u && (gA & 0x80u) == 0u))
    {
        const int cf = int(u.blendC == 0u ? gA : u.blendC == 1u ? da : u.blendFix);
        sr = ((int(Pick(u.blendA, gR, dr)) - int(Pick(u.blendB, gR, dr))) * cf >> 7) + int(Pick(u.blendD, gR, dr));
        sg = ((int(Pick(u.blendA, gG, dg)) - int(Pick(u.blendB, gG, dg))) * cf >> 7) + int(Pick(u.blendD, gG, dg));
        sb = ((int(Pick(u.blendA, gB, db)) - int(Pick(u.blendB, gB, db))) * cf >> 7) + int(Pick(u.blendD, gB, db));
    }

    // Dithering of 16 bit frames (the matrix's place the PS2's pixel, or the screen's), then the clamp (or the low byte kept)
    if (u.dither != 0u)
    {
        const uvec2 p = uvec2(gl_FragCoord.xy) / max(u.ditherScale, 1u);
        const uint cell = (p.y & 3u) * 4u + (p.x & 3u);
        const int dm = u.dimx[cell >> 2][cell & 3u];
        sr += dm;
        sg += dm;
        sb += dm;
    }
    const uint fr = u.colclamp != 0u ? uint(clamp(sr, 0, 255)) : uint(sr) & 0xFFu;
    const uint fg = u.colclamp != 0u ? uint(clamp(sg, 0, 255)) : uint(sg) & 0xFFu;
    const uint fb = u.colclamp != 0u ? uint(clamp(sb, 0, 255)) : uint(sb) & 0xFFu;
    const uint fa = gA | (u.fba != 0u ? 0x80u : 0u);
    const uint mask = u.fbmsk | gAlphaMask;
    uint written;
    if (u.frameKind == 2u)
    {
        uint c16 = (fr >> 3) | (fg >> 3) << 5 | (fb >> 3) << 10 | (fa & 0x80u) << 8;
        const uint m16 = ((mask >> 3) & 0x1Fu) | ((mask >> 6) & 0x3E0u) | ((mask >> 9) & 0x7C00u) | ((mask >> 16) & 0x8000u);
        c16 = (c16 & ~m16) | (fd16 & m16);
        written = (c16 & 31u) << 3 | ((c16 >> 5) & 31u) << 11 | ((c16 >> 10) & 31u) << 19 | ((c16 & 0x8000u) != 0u ? 0x80000000u : 0u);
    }
    else
    {
        const uint colour = fr | fg << 8 | fb << 16 | fa << 24;
        written = (colour & ~mask) | (fd & mask);
    }
    StoreColour(at, vec4(uvec4(written & 0xFFu, (written >> 8) & 0xFFu, (written >> 16) & 0xFFu, written >> 24)) / 255.0);
}

void main()
{
    // The texture's coordinates in texels (derivatives taken before anything diverges)
    vec2 uv = u.uvMode != 0u ? inStq.xy : inStq.xy / inStq.z * vec2(u.texSizeX, u.texSizeY);
    const vec2 uvAcross = dFdx(uv);
    const vec2 uvDown = dFdy(uv);
    const float depthAcross = dFdx(inDepth);
    const float depthDown = dFdy(inDepth);
    if (u.nativeTexel != 0u)
    {
        // The texture read where the GS reads it: the block's first sample's coordinates
        const vec2 block = floor(gl_FragCoord.xy / float(u.targetScale)) * float(u.targetScale);
        const vec2 back = gl_FragCoord.xy - (block + 0.5);
        uv = uv - uvAcross * back.x - uvDown * back.y;
    }

    // The depth at the pixel: the primitive's own when it's the same at every vertex, else interpolated (truncated, exact while
    // below 2^24)
    uint z = inZFlat;
    if (inZIsFlat == 0u)
    {
        const float dz = inDepth;
        z = dz < 16777216.0 ? uint(floor(max(dz, 0.0) + 1.0 / 64.0)) : uint(min(dz, 4294967040.0));
    }
    z = min(z, u.zmax);
    gZ = z;

    if (u.nativeZtst != 0u)
    {
        // A texture at the PS2's resolution made from upscaled buffers tested where the GS tests it: at the block's first sample,
        // against the depth there as the batch found it (else the samples near where the test changes pass with the texel of
        // the other side: a line along it)
        const vec2 block = floor(gl_FragCoord.xy / float(u.targetScale)) * float(u.targetScale);
        const vec2 back = gl_FragCoord.xy - (block + 0.5);
        const float here = inZIsFlat != 0u ? float(inZFlat) : inDepth - depthAcross * back.x - depthDown * back.y;
        uint there = texelFetch(depthCopy, ivec2(block), 0).r;
        there = u.depthKind == 2u ? there & 0xFFFFFFu : u.depthKind == 3u ? there & 0xFFFFu : there;
        const uint atBlock = min(uint(clamp(here, 0.0, 4294967040.0)), u.zmax);
        if ((u.nativeZtst == 2u && atBlock < there) || (u.nativeZtst == 3u && atBlock <= there))
        {
            discard;
        }
    }

    // The texture function (the vertexes' colours with 7 fraction bits, as the GS interpolates them)
    // (a hair added: a colour the same at every vertex, interpolated in float, can land a hair under itself)
    const uvec4 c7 = uvec4(max(floor(inColour * 128.0 + 1.0 / 32.0), 0.0));
    const uint va = c7.a >> 7;
    uint r = c7.r >> 7;
    uint g = c7.g >> 7;
    uint b = c7.b >> 7;
    uint a = va;
    if (u.textured != 0u)
    {
        // The GS's texel coordinates are exact (S/Q times the size, on its sixteenth of a texel grid); the GPU's interpolation can
        // land a hair under a texel's edge where the GS lands on it: a 256th of a texel puts it back on the GS's side
        uv += 1.0 / 256.0;
        vec4 t;
        if (u.gsSample != 0u)
        {
            t = GsSample(uv, inStq.z);
        }
        else if (u.region != 0u)
        {
            t = RegionSample(uv);
        }
        else
        {
            float lod = 0.0;
            if (u.mipmap != 0u)
            {
                lod = min(u.lodConst != 0u ? u.lodK : log2(1.0 / abs(inStq.z)) * u.lodL + u.lodK, u.lodMax);
            }
            if (u.texSnap > 0.0)
            {
                uv = floor(uv) + 0.5 / u.texSnap;
            }
            t = floor(textureLod(sampler2D(tex, smp), uv / vec2(u.texActualX, u.texActualY), lod) * 255.0 + 0.5);
        }
        if (u.texAlpha == 1u)
        {
            t.a = (u.aem != 0u && t.r + t.g + t.b == 0.0) ? 0.0 : float(u.ta0);
        }
        else if (u.texAlpha == 2u)
        {
            t.rgb = floor(t.rgb / 8.0) * 8.0;
            t.a = t.a >= 128.0 ? float(u.ta1) : ((u.aem != 0u && t.r + t.g + t.b == 0.0) ? 0.0 : float(u.ta0));
        }
        const uvec4 tx = uvec4(t);
        if (u.tfx == 1u)
        {
            r = tx.r;
            g = tx.g;
            b = tx.b;
            a = u.tcc != 0u ? tx.a : va;
        }
        else
        {
            // Modulate, and the highlights with the vertex's alpha added
            const uint add = u.tfx == 0u ? 0u : va;
            r = min(((tx.r * c7.r) >> 14) + add, 255u);
            g = min(((tx.g * c7.g) >> 14) + add, 255u);
            b = min(((tx.b * c7.b) >> 14) + add, 255u);
            a = u.tcc == 0u ? va : u.tfx == 0u ? min((tx.a * c7.a) >> 14, 255u) : u.tfx == 2u ? min(tx.a + va, 255u) : tx.a;
        }
    }

    // The alpha test: a failure keeps nothing, or keeps the frame, the depth or the frame's colour
    bool writeFrame = u.frameWrite != 0u;
    bool writeDepth = u.zWrite != 0u;
    uint alphaMask = 0u;
    if (u.alphaTest != 0u)
    {
        const bool pass = u.atst == 0u ? false : u.atst == 1u ? true : u.atst == 2u ? a < u.aref : u.atst == 3u ? a <= u.aref
                        : u.atst == 4u ? a == u.aref : u.atst == 5u ? a >= u.aref : u.atst == 6u ? a > u.aref : a != u.aref;
        if (!pass)
        {
            if (u.afail == 0u)
            {
                discard;
            }
            writeDepth = writeDepth && u.afail == 2u;
            writeFrame = writeFrame && u.afail != 2u;
            alphaMask = u.afail == 3u ? 0xFF000000u : 0u;
        }
    }

    // Fog
    if (u.fog != 0u)
    {
        const uint f = uint(max(floor(inFog + 1.0 / 4096.0), 0.0));
        r = (f * r + (255u - f) * u.fogR) >> 8;
        g = (f * g + (255u - f) * u.fogG) >> 8;
        b = (f * b + (255u - f) * u.fogB) >> 8;
    }

    gR = r;
    gG = g;
    gB = b;
    gA = a;
    gWriteFrame = writeFrame;
    gWriteDepth = writeDepth;
    gAlphaMask = alphaMask;

    // A pixel that writes nothing needn't wait for the others
    if (!writeFrame && !(writeDepth && u.depthKind != 0u))
    {
        discard;
    }

#if BLEND == 0
    beginInvocationInterlockARB();
#endif
    Resolve();
#if BLEND == 0
    endInvocationInterlockARB();
#endif
}
