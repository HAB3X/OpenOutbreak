#include "flash_shadows.h"

#include "growing.h"

enum { FACES = 6, SIDE = 512 };            // SIDE: of one direction's square, in dots

static Draw *draws;
static uint32_t draw_count, draw_room;

static void add_thrower(const Draw *thrower, uint32_t first_lamps) {
    draws = with_room(draws, &draw_room, draw_count + FACES, sizeof *draws);
    for (uint32_t face = 0; face < FACES; face++) {
        Draw *made = &draws[draw_count++];
        *made = *thrower;
        made->settings = (DrawSettings){{BLEND_ADD, FACTOR_ONE, FACTOR_ZERO}, DEPTH_ABOVE, true, true};
        made->scissor = (Rectangle){(int32_t)face * SIDE, 0, SIDE, SIDE};
        made->lamps = first_lamps + face;
        made->part_of_shadows = SEEN_BY_FLASH;
        made->into_second = made->each_sample = false;
    }
}

// Every part of the room names the brightest flash on it. One flash throws shadows: the first that is named.
static const MeshLamps *choose_flash(MeshList *meshes, bool wanted) {
    const MeshLamps *chosen = NULL;
    for (uint32_t i = 0; i < meshes->lamps_count; i++) {
        MeshLamps *lamps = &meshes->lamps[i];
        if (wanted && !chosen && lamps->throws_shadows >= 0)
            chosen = lamps;
        if (!chosen || lamps->throws_shadows != chosen->throws_shadows)
            lamps->throws_shadows = -1;
    }
    return chosen;
}

GraphicsTexture *flash_shadows_draw(const Graphics *graphics, const ShapeList *shapes, MeshList *meshes, bool wanted) {
    static GraphicsTexture *seen;
    const MeshLamps *chosen = choose_flash(meshes, wanted);
    if (!chosen)
        return NULL;
    MeshLamps look = *chosen;
    look.count = 0;
    const uint32_t before = meshes->lamps_count;
    for (look.face = 0; look.face < FACES; look.face++)
        *mesh_list_add_lamps(meshes) = look;
    draw_count = 0;
    for (uint32_t i = 0; i < shapes->draw_count; i++)
        if (shapes->draws[i].stops_light && (shapes->draws[i].mesh || shapes->draws[i].lamps))      // corners that are ready have no place in the room any more
            add_thrower(&shapes->draws[i], before + 1);
    if (!seen)
        seen = graphics->make_target(FACES * SIDE, SIDE, 1);
    Meshes used = mesh_list_for_card(meshes);
    graphics->draw(&(DrawList){.target = seen, .meshes = &used, .draws = draws, .draw_count = draw_count});
    meshes->lamps_count = before;           // the list may be drawn again
    return seen;
}

static void add_lit(const ShapeList *shapes, PartOfShadows part) {
    draws = with_room(draws, &draw_room, draw_count + shapes->draw_count, sizeof *draws);
    for (uint32_t i = 0; i < shapes->draw_count; i++) {
        if (!shapes->draws[i].lamps || !shapes->draws[i].stops_light)
            continue;
        Draw *made = &draws[draw_count++];
        *made = shapes->draws[i];
        made->settings = (DrawSettings){{BLEND_ADD, FACTOR_ONE, FACTOR_ZERO}, DEPTH_AT_LEAST, part == SOLID, part == SHADOWS_OF_FLASH};
        made->part_of_shadows = (uint8_t)part;
        made->into_second = made->each_sample = false;
    }
}

GraphicsTexture *flash_shadows_for_camera(const Graphics *graphics, GraphicsTexture *seen, const ShapeList *placed, MeshList *meshes, int32_t width, int32_t height) {
    static GraphicsTexture *shadows;
    static int32_t across, down;
    draw_count = 0;
    add_lit(placed, SOLID);
    add_lit(placed, SHADOWS_OF_FLASH);
    if (!draw_count)
        return NULL;                        // the letters and menus in front of the room
    if (shadows && (across != width || down != height)) {
        graphics->free_texture(shadows);
        shadows = NULL;
    }
    if (!shadows)
        shadows = graphics->make_target(width, height, 1);
    across = width, down = height;
    for (uint32_t i = 0; i < draw_count; i++)
        draws[i].scissor = (Rectangle){0, 0, width, height};
    Meshes used = mesh_list_for_card(meshes);
    graphics->draw(&(DrawList){.target = shadows, .shadows = seen, .meshes = &used, .draws = draws, .draw_count = draw_count});
    return shadows;
}
