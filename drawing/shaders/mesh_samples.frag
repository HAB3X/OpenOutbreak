// The colour of each sample of a dot of a mesh, for textures with holes: a triangle's own edges need no more than one colour a dot.
#version 440
#extension GL_GOOGLE_include_directive : require
#define WHERE sample
#include "mesh_dot.glsl"
