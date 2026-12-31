// What the filters are given (Graphics.filter).
layout(location = 0) in vec2 place;
layout(location = 0) out vec4 result;
layout(std140, set = 1, binding = 0) uniform Constants { vec4 size; };       // 1 / width, 1 / height, width, height of the first source
