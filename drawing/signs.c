#include "signs.h"

#include <stdlib.h>

#include "../platform/port.h"
#include "../platform/prompt.h"
#include "textures.h"

typedef struct Made {
    struct Made *next;
    const PictureSign *sign;
    uint32_t version;
    GraphicsTexture *texture;
    int32_t width, height;
    int32_t first;                   // from its top to the middle of its first line
    float x;
} Made;
static Made *all;

static const Made *made_now(const Graphics *graphics, const EnglishPicture *whole, const PictureSign *sign) {
    uint32_t version = prompts_version() * 8 + row_has;           // a row moves when a sign joins it
    Made *made = all;
    while (made && made->sign != sign)
        made = made->next;
    if (made && made->version == version)
        return made;
    if (made) {
        texture_free_later(made->texture);
    } else {
        made = malloc(sizeof *made);
        if (!made)
            stop_program("no memory for an English sign");
        *made = (Made){.next = all, .sign = sign};
        all = made;
    }
    SignLayout layout = english_sign_layout(whole, sign);
    Picture picture = english_sign_draw(whole, sign, &layout, &made->first);
    made->x = layout.x;
    made->version = version;
    made->width = picture.width;
    made->height = picture.height;
    made->texture = graphics->make_texture(picture.width, picture.height, 1, picture.dots);
    picture_free(&picture);
    return made;
}

GraphicsTexture *sign_texture(const Graphics *graphics, const EnglishPicture *picture, ShapeCorner corners[2], float scale, GraphicsTexture *texture, bool *added) {
    ShapeCorner *a = &corners[0], *b = &corners[1];
    const PictureSign *sign = english_sign_find(picture, (float[2]){a->s, a->t}, (float[2]){b->s, b->t}, a->x / scale);
    if (!sign)
        return texture;
    *added = sign->line >= 0;
    const Made *made = made_now(graphics, picture, sign);
    float width = (float)(made->width - 2 * SIGN_EDGE), left = a->x / scale, right = b->x / scale, middle = *added ? (float)sign->line : (a->y + b->y) / 2 + (float)sign->down;
    float x = made->x >= 0 ? made->x : sign->words.side == WORDS_LEFT ? left : sign->words.side == WORDS_RIGHT ? right - width : (left + right - width) / 2;
    a->x = (x - (float)SIGN_EDGE) * scale;
    b->x = a->x + (float)made->width * scale;
    a->y = middle - (float)made->first;
    b->y = a->y + (float)made->height;
    a->s = a->t = 0.5f;                       // as the menus' pictures: half a dot in (port/drawing/sprites.c)
    b->s = (float)made->width + 0.5f;
    b->t = (float)made->height + 0.5f;
    return made->texture;
}
