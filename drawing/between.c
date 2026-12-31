#include "between.h"

#include "flat_between.h"
#include "growing.h"
#include "mesh_between.h"
#include "shadow_between.h"

static bool started;                        // for this step
static const ShapeList *step_shapes;
static ShapeList shapes;                    // of the picture between, with its meshes
static MeshList meshes;

static Draw *add_like(const Draw *draw) {
    shapes.draws = with_room(shapes.draws, &shapes.draw_room, shapes.draw_count + 1, sizeof *shapes.draws);
    shapes.draws[shapes.draw_count] = *draw;
    return &shapes.draws[shapes.draw_count++];
}

static void add_vertices(const Draw *draw, const Vertex *from) {
    Draw *made = add_like(draw);
    made->first = shapes.vertex_count;
    shapes.vertices = with_room(shapes.vertices, &shapes.vertex_room, shapes.vertex_count + draw->count, sizeof *shapes.vertices);
    for (uint32_t i = 0; i < draw->count; i++)
        shapes.vertices[shapes.vertex_count++] = from[draw->first + i];
}

static void place(Draw *draw, const MeshDraw *mesh) {
    draw->first = mesh->first;
    draw->count = mesh->count;
    draw->block = mesh->block;
    draw->bones = mesh->bones;
    draw->lamps = mesh->lamps;
}

static void add_mesh(const Draw *draw, uint32_t number) {
    const MeshDraw *cut, *own = mesh_between_add(number, &meshes, &cut);
    if (cut) {
        Draw *rest = add_like(draw);
        rest->mesh = NULL;
        rest->ready = true;
        place(rest, cut);
    }
    place(add_like(draw), own);
}

PictureLists between_at(const ShapeList *before, ShapeList *now, float part) {
    if (!started) {
        step_shapes = now;
        mesh_between_start(mesh_list_before(), mesh_list());
        flat_between_start(before, now);
        shadow_between_start();
        started = true;
    }
    const ShapeList *step = step_shapes;
    shapes_clear(&shapes);
    mesh_list_empty(&meshes);
    mesh_between_at(part);
    const Vertex *vertices = flat_between_at(part);
    uint32_t mesh = 0;                      // the draws of meshes come in the same order in both lists
    bool has_shadows = false;
    for (uint32_t i = 0; i < step->draw_count; i++) {
        const Draw *draw = &step->draws[i];
        if (draw->mesh)
            add_mesh(draw, mesh);
        else if (is_shadow_face(draw)) {
            if (!has_shadows)
                shadow_between_add(&shapes, part);
            has_shadows = true;
        } else if (!draw->ready)            // what was cut is cut anew, with its mesh
            add_vertices(draw, vertices);
        mesh += draw->mesh || draw->ready;
    }
    return (PictureLists){&shapes, &meshes};
}

void between_next(void) {
    started = false;
    shadow_between_next();
}
