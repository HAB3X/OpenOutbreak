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

// Specialisation constants (step V5). A draw's features are the constants above; a pipeline made for one set of them has them
// compiled in (the driver folds the branches away), and the general pipeline reads them from the uniform block. kSpecialised is 0
// in the general pipeline (every c_ below is then unused) and 1 in a specialised one, whose c_ constants carry the draw's values.
// S_name is what the shader reads. The order here is the order of SpecFields in vulkandraw.cpp: constant_id 1 is its first
layout(constant_id = 0) const uint kSpecialised = 0u;
layout(constant_id = 1) const uint c_textured = 0u;
layout(constant_id = 2) const uint c_tfx = 0u;
layout(constant_id = 3) const uint c_tcc = 0u;
layout(constant_id = 4) const uint c_fog = 0u;
layout(constant_id = 5) const uint c_uvMode = 0u;
layout(constant_id = 6) const uint c_texAlpha = 0u;
layout(constant_id = 7) const uint c_mipmap = 0u;
layout(constant_id = 8) const uint c_lodConst = 0u;
layout(constant_id = 9) const uint c_nativeTexel = 0u;
layout(constant_id = 10) const uint c_region = 0u;
layout(constant_id = 11) const uint c_gsSample = 0u;
layout(constant_id = 12) const uint c_dither = 0u;
layout(constant_id = 13) const uint c_frameKind = 0u;
layout(constant_id = 14) const uint c_frameWrite = 0u;
layout(constant_id = 15) const uint c_depthKind = 0u;
layout(constant_id = 16) const uint c_ztst = 0u;
layout(constant_id = 17) const uint c_zWrite = 0u;
layout(constant_id = 18) const uint c_nativeZtst = 0u;
layout(constant_id = 19) const uint c_alphaTest = 0u;
layout(constant_id = 20) const uint c_atst = 0u;
layout(constant_id = 21) const uint c_afail = 0u;
layout(constant_id = 22) const uint c_date = 0u;
layout(constant_id = 23) const uint c_datm = 0u;
layout(constant_id = 24) const uint c_blend = 0u;
layout(constant_id = 25) const uint c_blendA = 0u;
layout(constant_id = 26) const uint c_blendB = 0u;
layout(constant_id = 27) const uint c_blendC = 0u;
layout(constant_id = 28) const uint c_blendD = 0u;
layout(constant_id = 29) const uint c_pabe = 0u;
layout(constant_id = 30) const uint c_colclamp = 0u;
layout(constant_id = 31) const uint c_fba = 0u;
layout(constant_id = 32) const uint c_magLinear = 0u;
layout(constant_id = 33) const uint c_mmin = 0u;
layout(constant_id = 34) const uint c_mxl = 0u;
layout(constant_id = 35) const uint c_levelCount = 0u;
#define S_textured (kSpecialised != 0u ? c_textured : u.textured)
#define S_tfx (kSpecialised != 0u ? c_tfx : u.tfx)
#define S_tcc (kSpecialised != 0u ? c_tcc : u.tcc)
#define S_fog (kSpecialised != 0u ? c_fog : u.fog)
#define S_uvMode (kSpecialised != 0u ? c_uvMode : u.uvMode)
#define S_texAlpha (kSpecialised != 0u ? c_texAlpha : u.texAlpha)
#define S_mipmap (kSpecialised != 0u ? c_mipmap : u.mipmap)
#define S_lodConst (kSpecialised != 0u ? c_lodConst : u.lodConst)
#define S_nativeTexel (kSpecialised != 0u ? c_nativeTexel : u.nativeTexel)
#define S_region (kSpecialised != 0u ? c_region : u.region)
#define S_gsSample (kSpecialised != 0u ? c_gsSample : u.gsSample)
#define S_dither (kSpecialised != 0u ? c_dither : u.dither)
#define S_frameKind (kSpecialised != 0u ? c_frameKind : u.frameKind)
#define S_frameWrite (kSpecialised != 0u ? c_frameWrite : u.frameWrite)
#define S_depthKind (kSpecialised != 0u ? c_depthKind : u.depthKind)
#define S_ztst (kSpecialised != 0u ? c_ztst : u.ztst)
#define S_zWrite (kSpecialised != 0u ? c_zWrite : u.zWrite)
#define S_nativeZtst (kSpecialised != 0u ? c_nativeZtst : u.nativeZtst)
#define S_alphaTest (kSpecialised != 0u ? c_alphaTest : u.alphaTest)
#define S_atst (kSpecialised != 0u ? c_atst : u.atst)
#define S_afail (kSpecialised != 0u ? c_afail : u.afail)
#define S_date (kSpecialised != 0u ? c_date : u.date)
#define S_datm (kSpecialised != 0u ? c_datm : u.datm)
#define S_blend (kSpecialised != 0u ? c_blend : u.blend)
#define S_blendA (kSpecialised != 0u ? c_blendA : u.blendA)
#define S_blendB (kSpecialised != 0u ? c_blendB : u.blendB)
#define S_blendC (kSpecialised != 0u ? c_blendC : u.blendC)
#define S_blendD (kSpecialised != 0u ? c_blendD : u.blendD)
#define S_pabe (kSpecialised != 0u ? c_pabe : u.pabe)
#define S_colclamp (kSpecialised != 0u ? c_colclamp : u.colclamp)
#define S_fba (kSpecialised != 0u ? c_fba : u.fba)
#define S_magLinear (kSpecialised != 0u ? c_magLinear : u.magLinear)
#define S_mmin (kSpecialised != 0u ? c_mmin : u.mmin)
#define S_mxl (kSpecialised != 0u ? c_mxl : u.mxl)
#define S_levelCount (kSpecialised != 0u ? c_levelCount : u.levelCount)
