#version 450
// The overlay's vertex shader (overlaygl.cpp's VertexSource): a vertex's pixel to the clip space, its coordinate on. Vulkan's y goes
// down as the overlay's does, so unlike OpenGL's there is no flip. The draw's constants are the push constants (overlay.frag's)
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 uv;
layout(push_constant) uniform Push
{
    vec4 rect;
    vec4 fillTop;
    vec4 fillBottom;
    vec4 borderColour;
    vec4 tint;
    vec2 viewport;
    vec2 offset;
    float radius;
    float border;
    float blur;
    float scale;
    float time;
    int mode;
    int pad0;
    int pad1;
} u;
layout(location = 0) out vec2 pixel;
layout(location = 1) out vec2 texel;
void main()
{
    pixel = position;
    texel = uv;
    gl_Position = vec4(position.x / u.viewport.x * 2.0 - 1.0, position.y / u.viewport.y * 2.0 - 1.0, 0.0, 1.0);
}
