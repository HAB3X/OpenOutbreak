#version 450
#extension GL_GOOGLE_include_directive : require
// The draw's vertex shader (Metal's DrawVertex): the HwVertexes' pixel coordinates (at the target's scale, row 0 the top) to the
// clip space, their colours, texture coordinates, fog and depth passed on, and whether the primitive's depth is the same at all
// its vertexes (then that is its depth, exactly: a float holds 24 bits). A point is drawn as two triangles (a square pointSize
// across round it), so a point of the scale's size needs no wide points.

#include "draw.glsl"

struct Vertex
{
    float x;
    float y;
    uint z;
    uint colour;
    float s;
    float t;
    float q;
    float fog;
};

layout(std430, set = 0, binding = 1) readonly buffer Vertices { Vertex vertices[]; };

layout(location = 0) noperspective out vec4 outColour;
layout(location = 1) noperspective out vec3 outStq;
layout(location = 2) noperspective out float outFog;
layout(location = 3) noperspective out float outDepth;
layout(location = 4) flat out uint outZFlat;
layout(location = 5) flat out uint outZIsFlat;

void main()
{
    uint index = uint(gl_VertexIndex);
    float shiftX = 0.0;
    float shiftY = 0.0;
    if (u.topology == 2u)
    {
        // The square's corners in the order of its two triangles
        const uint corners[6] = uint[6](0u, 1u, 2u, 1u, 3u, 2u);
        const uint corner = corners[index % 6u];
        shiftX = (corner & 1u) != 0u ? 0.5 * u.pointSize : -0.5 * u.pointSize;
        shiftY = (corner & 2u) != 0u ? 0.5 * u.pointSize : -0.5 * u.pointSize;
        index = index / 6u;
    }

    const Vertex v = vertices[index];
    gl_Position = vec4((v.x + shiftX) / u.viewWidth * 2.0 - 1.0, (v.y + shiftY) / u.viewHeight * 2.0 - 1.0, 0.0, 1.0);
    outColour = vec4(float(v.colour & 255u), float((v.colour >> 8) & 255u), float((v.colour >> 16) & 255u), float(v.colour >> 24));
    outStq = vec3(v.s, v.t, v.q);
    outFog = v.fog;
    outDepth = float(min(v.z, u.zmax));
    const uint per = u.topology == 2u ? 1u : u.perPrimitive;
    const uint first = index / per * per;
    bool same = true;
    for (uint i = 0u; i < per; i++)
    {
        same = same && vertices[first + i].z == v.z;
    }
    outZFlat = min(v.z, u.zmax);
    outZIsFlat = same ? 1u : 0u;
}
