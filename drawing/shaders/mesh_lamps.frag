// As mesh.frag, with each dot lit by itself.
#version 440
#extension GL_GOOGLE_include_directive : require
#define WHERE centroid
#include "mesh_lamps.glsl"
