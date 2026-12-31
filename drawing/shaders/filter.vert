// One triangle that covers the whole target. `place` goes from 0 to 1 across and down.
#version 440

layout(location = 0) out vec2 place;

void main() {
    place = vec2(gl_VertexIndex == 1 ? 2.0 : 0.0, gl_VertexIndex == 2 ? 2.0 : 0.0);
    gl_Position = vec4(place.x * 2.0 - 1.0, 1.0 - place.y * 2.0, 0.0, 1.0);
}
