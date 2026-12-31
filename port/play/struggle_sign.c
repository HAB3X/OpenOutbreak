/* "[E] Struggle", while something holds our character. The disc says nowhere that hammering a button helps. */
#include "title_decls.h"
#include "port/menus/menus.h"
#include "port/play/play.h"
#include "port/text/lines.h"

void draw_text_at_cursor(u8 *text);
void set_active_font_draw_order(s32 order);
void set_active_font_palette_index(s32 index);

/* Where the game writes its own lines in play, in the letters and the colour it writes them. */
void port_show_struggle(void) {
    enum { MIDDLE = 320, Y = 380, LETTER = 20, LONGEST = 48 };
    char line[LONGEST];

    if (!struggling_helps() || !key_sign("play:circle", line, LONGEST - 16)) {
        return;
    }
    strcat(line, english_shows() ? " Struggle" : " \x82\xD3\x82\xE8\x82\xD9\x82\xC7\x82\xAF");          /* furihodoke */
    set_active_font_draw_order(-2);
    set_font_square_size(LETTER);
    set_active_font_palette_index(0);
    set_active_font_packed_rgba(0x80808080);
    set_active_font_cursor_xy(MIDDLE - text_width(line, LETTER) / 2, Y);
    draw_text_at_cursor((u8 *)line);
}
