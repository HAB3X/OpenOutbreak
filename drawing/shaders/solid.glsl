// Whether a lit mesh has something at this dot: no hole in its texture, and nothing that its program leaves out.
#include "left_out.glsl"

bool is_solid() {
    return !is_left_out() &&
           ((effects & TEXTURE) == 0u || alpha_passes(picture_colour(texture_place * vec2(textureSize(picture, 0)), effects | SHARP).a, effects));
}
