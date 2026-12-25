// What the draw's vertex and fragment shaders share (draw.vert, draw.frag): the draw's constants, one uniform block. The same
// 60 scalars in the same order as DrawUniforms in vulkandraw.cpp (std140: scalars one after another, then the vectors from a
// multiple of 16 bytes). It is Metal's DrawUniforms and VertexUniforms (metalshaders.h) in one.

layout(set = 0, binding = 0, std140) uniform Draw
{
    // The target's size in samples, the point's size, the vertexes a primitive has, the depth's largest value, the topology
    // (0 triangles, 1 lines, 2 points: drawn as two triangles each)
    float viewWidth;
    float viewHeight;
    float pointSize;
    uint perPrimitive;
    uint zmax;
    uint topology;
    // The texture: the GS's size, the texture's own, the snap for a target at a higher scale, the target's scale, the level of
    // detail's constant, its slope and its largest level
    float texSizeX;
    float texSizeY;
    float texActualX;
    float texActualY;
    float texSnap;
    int targetScale;
    float lodK;
    float lodL;
    float lodMax;
    uint ta0;
    uint ta1;
    uint aem;
    uint fogR;
    uint fogG;
    uint fogB;
    // The frame (its kind: 0 32 bit, 1 24 bit, 2 16 bit; its mask; whether it is written) and the depth buffer (its kind: 1 Z32,
    // 2 Z24, 3 Z16, 0 none; the test; whether it is written)
    uint frameKind;
    uint fbmsk;
    uint frameWrite;
    uint depthKind;
    uint ztst;
    uint zWrite;
    uint alphaTest;
    uint atst;
    uint aref;
    uint afail;
    uint date;
    uint datm;
    uint blend;
    uint blendA;
    uint blendB;
    uint blendC;
    uint blendD;
    uint blendFix;
    uint pabe;
    uint colclamp;
    uint fba;
    uint dither;
    uint ditherScale;
    // The GS's sampling: the texture's levels, the magnification filter, MMIN, MXL
    uint levelCount;
    uint magLinear;
    uint mmin;
    uint mxl;
    // The draw's features: textured, TFX, TCC, fog, UV coordinates, the texture's alpha from TEXA (1 24 bit, 2 16 bit), mipmaps,
    // a constant level of detail, the texel at the block's first sample, region modes, the GS's own sampling, the depth test at
    // the GS's sample point (its ZTST, 0 for the test at each sample)
    uint textured;
    uint tfx;
    uint tcc;
    uint fog;
    uint uvMode;
    uint texAlpha;
    uint mipmap;
    uint lodConst;
    uint nativeTexel;
    uint region;
    uint gsSample;
    uint nativeZtst;
    // The dither matrix (16 signed values, four in a vector), the wrap modes (WMS, WMT), the region's filter and the samples a
    // texel; MINU, MAXU, MINV, MAXV
    ivec4 dimx[4];
    ivec4 regionMode;
    ivec4 regionBounds;
} u;
