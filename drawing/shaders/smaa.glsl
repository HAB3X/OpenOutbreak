// The settings for SMAA's own code (third_party/smaa).
#include "filter.glsl"
#define SMAA_GLSL_4
#define SMAA_RT_METRICS size
#define SMAA_INCLUDE_VS 1
#define SMAA_INCLUDE_PS 1
#define SMAA_THRESHOLD 0.03             // its usual 0.1 finds no edge in rooms as dark as these
#define SMAA_MAX_SEARCH_STEPS 32
#define SMAA_MAX_SEARCH_STEPS_DIAG 16
#define SMAA_CORNER_ROUNDING 25
#include "../../third_party/smaa/SMAA.hlsl"
