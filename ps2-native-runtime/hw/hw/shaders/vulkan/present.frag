#version 450
#extension GL_GOOGLE_include_directive : require
// The plain picture (presentgl.cpp's FragmentSource): the sharp scaling's place, then the look

#include "present.glsl"

void main()
{
    vec2 at = u.scaling.x > 0.5 ? SharpPlace(place, 1.0 / u.texel, u.viewSize) : place;
    colour = Finish(texture(picture, at).rgb);
}
