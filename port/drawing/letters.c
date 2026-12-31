/* Letters (font.c, drawlist.c). The engine's text code is the game's own: it reads the string, finds each letter's number in the font
   and works out its place, its colour and its shadow. Only what it did with a letter then is ours: the font's file stays where it is
   and is a texture as a whole, and a letter is one box of it.

   The engine keeps letters in a list until the end of the step, so that text lies over all pictures. The renderer keeps that list. */
#include "common.h"
#include "ps2mem.h"
#include "system.h"
#include "options.h"
#include "drawlist.h"
#include "capcom/render_state.h"
#include "engine_drawing_decls.h"
#include "font_decls.h"
#include "port/drawing/renderer.h"

#define PALETTE_BYTES 64            /* 16 colours */

extern DrawList gDrawList;
extern DrawList gFontDrawList;
void DrawList_BuildSecond(void);
void Loading_Request(void);
f32 screen_x(s32 x);                /* sprites.c */

/* The engine only hands this on to append_font_texture_glyph_packet, so the place in the font's file will do. */
u8 *expand_glyph_pixels_for_frame(DrawList *list, s32 letter) {
    return list->font + letter * list->glyphBytes;
}

u32 red_and_blue_swapped(u32 colour) {
    return (colour & 0xFF00FF00) | ((colour >> 16) & 0xFF) | ((colour & 0xFF) << 16);
}

/* Lines written down the screen are prepared: LoadingText_Show has each letter's dots unpacked into a place of its own, turned where it must
   be, and later hands that place to append_font_texture_glyph_packet. Only which letter it is gets written there. */
typedef struct PreparedLetter {
    u32 number;
    s32 turned;
} PreparedLetter;

u8 *expand_glyph_2bit_to_4bit(DrawList *list, u32 letter, u8 *place) {
    ((PreparedLetter *)place)->number = letter;
    ((PreparedLetter *)place)->turned = list->turned;
    return place + gDrawList.uploadBytes;
}

/* Draws one letter, `half` as wide for the Latin ones. Returns the list's end, which stays where it is. */
u32 *append_font_texture_glyph_packet(DrawList *list, u32 *end, u8 *letter, s32 half) {
    DrawList *font = &gDrawList;        /* the prepared letters are of its font too */
    s32 prepared = list != font;
    LetterSheet sheet;
    ShapeCorner c[2];
    u32 colour = red_and_blue_swapped(list->color);

    sheet.number = font->mode;
    sheet.palette_number = list->clutIndex;
    sheet.size = font->glyphSize;
    sheet.count = font->glyphs;
    sheet.bytes_a_letter = font->glyphBytes;
    sheet.packed = font->packed;
    sheet.turned = prepared && ((PreparedLetter *)letter)->turned;
    sheet.letters = (u32)font->font;
    sheet.palette = (u32)list->clut + list->clutIndex * PALETTE_BYTES;
    c[0].x = screen_x(list->x);
    c[0].y = list->y;
    c[1].x = c[0].x + screen_x(list->size >> half);
    c[1].y = list->y + list->height;
    c[0].z = c[1].z = list->z;
    c[0].colour = c[1].colour = colour;
    /* Half a dot in, as with the menus' pictures */
    c[0].s = c[0].t = 0.5f;
    c[1].s = (list->glyphSize >> half) + 0.5f;
    c[1].t = list->glyphSize + 0.5f;
    renderer_letter(&sheet, prepared ? ((PreparedLetter *)letter)->number : (letter - font->font) / font->glyphBytes, c);
    if (list->sendNow != 0) {
        renderer_letters_drawn();
    }
    return end;
}

/* Beginnings and ends of the PS2's lists: nothing to say to the renderer. */
u32 *append_font_blend_and_clamp_packet(u32 *end, s32 size) {
    return end;
}

u32 *append_font_palette_uploads(DrawList *list, u32 *end) {
    return end;
}

u32 *end_font_packet_segment(u32 *end, u32 first) {
    return end;
}

static void begin_next(DrawList *list) {
    list->cur ^= 1;
    list->ptr = list->buf[list->cur];
    list->lastCount = list->count;
    list->count = 0;
}

/* The end of a step, for font 7 */
void DrawList_PublishMain(void) {
    if (gOptions.fontReady == 0 && gOptions.unk2A == 0) {
        return;
    }
    if (gDrawList.count != 0) {
        Render_ApplyState(RS_ALPHA_TEST, RS_CMP_NOTEQUAL);
        Render_ApplyState(RS_ALPHA_REF, 0);
        Render_ApplyState(RS_ZWRITE, gDrawList.unkA0 != 0);
        renderer_letters_drawn();
    }
    begin_next(&gDrawList);
}

/* The end of a step: draws its letters over everything else. */
void DrawList_SendFrame(void) {
    if (gDrawList.sendNow != 0) {
        gDrawList.bytesLeft = gDrawList.bufferBytes;
        begin_next(&gDrawList);
        Loading_Request();
        return;
    }
    if (gDrawList.mode == 7) {
        DrawList_PublishMain();
        return;
    }
    Render_ApplyState(RS_ALPHA_TEST, RS_CMP_NOTEQUAL);
    Render_ApplyState(RS_ALPHA_REF, 0);
    Render_ApplyState(RS_ZWRITE, 0);
    if (gOptions.fontReady == 0 && gOptions.unk2A == 0) {
        return;
    }
    if (gOptions.unk2A != 0) {          /* the second list: the lines of the loading screen */
        s32 first = gDrawList.unk88 <= 0;
        DrawList_BuildSecond();
        renderer_letters_drawn();
        begin_next(&gFontDrawList);
        if (first) {
            Loading_Request();
        }
        return;
    }
    if (gDrawList.unk88 > 0) {
        if (gDrawList.count != 0) {
            renderer_letters_drawn();
            Render_ApplyState(RS_ZWRITE, 1);
        }
        begin_next(&gDrawList);
    } else if (gDrawList.unk88 == 0) {
        gDrawList.unk88++;
    }
    Loading_Request();
}
