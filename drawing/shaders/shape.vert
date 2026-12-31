// One corner of a triangle: the renderer has already worked out its place.
#version 440

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 texture_place;
layout(location = 2) in vec4 colour;           // 0 to 1 for 0 to 255
layout(location = 3) in uint effects;

layout(location = 0) out vec2 out_texture_place;
layout(location = 1) out vec4 out_colour;
layout(location = 2) flat out uint out_effects;

void main() {
    gl_Position = vec4(place, 1.0);
    out_texture_place = texture_place;
    out_colour = colour * 255.0;
    out_effects = effects;
}
