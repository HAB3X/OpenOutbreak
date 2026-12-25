#version 450
// The window's drawing of a picture: a quad over the viewport from the vertex number alone (a strip of four), the picture's
// coordinate 0 to 1 over it, its top row at the top (presentgl.cpp's vertex shader; Vulkan's y goes down as the picture's does,
// so there is no flip)
layout(location = 0) out vec2 place;
void main()
{
    vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    place = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
