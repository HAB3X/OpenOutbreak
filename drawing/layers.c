#include "layers.h"

#include <stddef.h>

#include "calm.h"
#include "flash_shadows.h"
#include "seeing.h"
#include "smaa_tables.h"

// A target that is made again when it has to have another size.
typedef struct Kept {
    GraphicsTexture *texture;
    int32_t width, height, samples;
} Kept;

static GraphicsTexture *seen_by_flash;     // null without a flash that throws shadows
// The room and what lies over it may differ in size and samples. Each has a second picture of its own, or the two would make it again for each other in every picture.
static Kept finished, room, room_second, second, smoothed, edges, weights;

static GraphicsTexture *target(const Graphics *graphics, Kept *kept, int32_t width, int32_t height, int32_t samples) {
    if (kept->texture && (kept->width != width || kept->height != height || kept->samples != samples)) {
        graphics->free_texture(kept->texture);
        kept->texture = NULL;
    }
    if (!kept->texture)
        *kept = (Kept){graphics->make_target(width, height, samples), width, height, samples};
    return kept->texture;
}

// How many of the draws belong to the room: all up to the last that is not a flat piece in front of everything (depth.h).
static uint32_t room_ends(const ShapeList *list) {
    const float FRONT = 0.5f;
    uint32_t end = list->draw_count;
    for (; end; end--) {
        const Draw *draw = &list->draws[end - 1];
        if (draw->mesh || draw->ready || draw->into_second || draw->texture == SECOND_PICTURE || list->vertices[draw->first].depth <= FRONT)
            return end;
    }
    return 0;
}

static bool has_mesh(const ShapeList *list, uint32_t end) {
    for (uint32_t i = 0; i < end; i++)
        if (list->draws[i].mesh || list->draws[i].ready)
            return true;
    return false;
}

static void draw_part(const Graphics *graphics, const ShapeList *list, MeshList *used, uint32_t from, uint32_t to, const View *view, GraphicsTexture *into,
                      Kept *beside, int32_t samples, bool goes_on) {
    static ShapeList placed;
    shapes_place(list, from, to, view, &placed);
    mesh_list_place(used, view);
    GraphicsTexture *shadows = seen_by_flash ? flash_shadows_for_camera(graphics, seen_by_flash, &placed, used, (view->across + 1) / 2, (view->down + 1) / 2) : NULL;
    GraphicsTexture *other = target(graphics, beside, view->across, view->down, samples);
    Meshes meshes = mesh_list_for_card(used);
    bool uses_second = shapes_use_second(&placed, other);
    graphics->draw(&(DrawList){into, uses_second ? other : NULL, shadows, goes_on, placed.vertices, placed.vertex_count, &meshes, placed.draws,
                               placed.draw_count});
}

static void filter(const Graphics *graphics, Filter which, GraphicsTexture *into, const Kept *a, GraphicsTexture *b, GraphicsTexture *c) {
    const float size[FILTER_NUMBERS] = {1 / (float)a->width, 1 / (float)a->height, (float)a->width, (float)a->height};
    graphics->filter(which, into, (GraphicsTexture *const[FILTER_SOURCES]){a->texture, b, c}, size);
}

static const Kept *smooth_edges(const Graphics *graphics, const Kept *from) {
    SmaaTables tables = smaa_tables(graphics);
    target(graphics, &edges, from->width, from->height, 0);
    target(graphics, &weights, from->width, from->height, 0);
    target(graphics, &smoothed, from->width, from->height, 0);
    filter(graphics, FILTER_EDGES, edges.texture, from, NULL, NULL);
    filter(graphics, FILTER_WEIGHTS, weights.texture, &edges, tables.areas, tables.lengths);
    filter(graphics, FILTER_MIX, smoothed.texture, from, weights.texture, NULL);
    return &smoothed;
}

// The room is drawn as large as fits into the size that was set, in the picture's own shape.
static int32_t resized(int32_t dots, int32_t width, int32_t height, PictureSize to) {
    bool by_width = (int64_t)to.across * height <= (int64_t)to.down * width;
    int64_t part = by_width ? to.across : to.down, whole = by_width ? width : height;
    return to.across ? (int32_t)((dots * part + whole / 2) / whole) : dots;
}

FinishedPicture layers_draw(const Graphics *graphics, const ShapeList *list, MeshList *meshes, PictureSettings settings, int32_t game_width,
                            int32_t game_height, int32_t width, int32_t height, int32_t tv_across, int32_t shown_across) {
    static const int32_t samples_of[] = {[EDGES_OFF] = 1, [EDGES_SMAA] = 1, [EDGES_MSAA_2] = 2, [EDGES_MSAA_4] = 4, [EDGES_MSAA_8] = 8};
    View screen = {(float)game_width, (float)game_height, width, height, tv_across, shown_across};
    GraphicsTexture *into = target(graphics, &finished, width, height, 1);
    seen_by_flash = flash_shadows_draw(graphics, list, meshes, settings.dynamic_lights == DYNAMIC_LIGHTS_HIGH);
    uint32_t end = !settings.resolution.across && settings.edges == EDGES_OFF && !seeing(SEEING_LESS_FLASHING) ? 0 : room_ends(list);
    if (!has_mesh(list, end)) {
        draw_part(graphics, list, meshes, 0, list->draw_count, &screen, into, &second, 1, false);
        return (FinishedPicture){calm_picture(graphics, into, width, height), width, height};
    }
    View own = screen;
    own.across = resized(width, width, height, settings.resolution);
    own.down = resized(height, width, height, settings.resolution);
    own.tv_across = resized(tv_across, width, height, settings.resolution);
    own.shown_across = resized(shown_across, width, height, settings.resolution);
    int32_t samples = samples_of[settings.edges] > 1 ? graphics->samples(samples_of[settings.edges]) : 1;
    draw_part(graphics, list, meshes, 0, end, &own, target(graphics, &room, own.across, own.down, samples), &room_second, samples, false);
    const Kept *drawn = settings.edges == EDGES_SMAA ? smooth_edges(graphics, &room) : &room;
    const Kept calm = {calm_picture(graphics, drawn->texture, drawn->width, drawn->height), drawn->width, drawn->height, 0};      // the room alone: letters stay as they are
    filter(graphics, FILTER_SCALE, into, &calm, NULL, NULL);
    draw_part(graphics, list, meshes, end, list->draw_count, &screen, into, &second, 1, true);
    return (FinishedPicture){into, width, height};
}
