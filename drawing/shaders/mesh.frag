// The colour of one dot of a mesh.
#version 440
#extension GL_GOOGLE_include_directive : require
// Inside the triangle, when it covers only a part of the dot: the middle may lie outside, where the texture shows something else.
#define WHERE centroid
#include "mesh_dot.glsl"
