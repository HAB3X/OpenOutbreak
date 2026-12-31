// As mesh_samples.frag, with each sample lit by itself.
#version 440
#extension GL_GOOGLE_include_directive : require
#define WHERE sample
#include "mesh_lamps.glsl"
