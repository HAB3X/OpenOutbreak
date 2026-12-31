/* The game's side of the mesh tests: loads one mesh of a model file and draws it with the game's own C, as load_model_parts and the drawing
   code do, but with a camera, lights and bones of the test's choosing. */
#include "common.h"
#include "ps2mem.h"
#include "capcom/render_state.h"
#include "camera.h"
#include "model.h"
#include "game.h"
#include "options.h"
#include "vu0.h"
#include "system.h"
#include "capcom/fllight.h"
#include "engine_decls.h"
#include "capcom/model_2.h"
#include "tests/meshes/draw_mesh.h"

#define NO_COPY 4               /* every loader's setting: D_00218E30 */
#define VIEW_BONES 32
#define WHITE 0xFFFFFFFF

extern Camera gCamera;
extern ModelEntry gClayStore[];
extern ModelEntry *gClays;
extern u32 flSystemRenderState;

s32 plAMOGetModelAttribute(u32 *out, void *model, u32 mesh);
s32 plAMOGetMaterialListNum(void *model, u32 mesh);
s32 plAMOGetMaterialList(void *model, u32 mesh, s32 *out);
void *plAMOGetMaterialData(void *model, u32 material);
s32 plAMOCreateClayFromImage(void *out, void *model, u32 mesh);
s32 flCreateClayHandle(void *mesh, u32 flags);
s32 flExecuteClay(u32 clay, s32 unused);
s32 flReleaseClayHandle(u32 clay);
void write_part_render_commands(u32 *settings, ModelPart *part);
void flPS2SystemTmpBuffFlush(void);
void Camera_SetDefaults(void);
void Camera_SendToRenderer(void);

/* A model file's material: the colours in the order load_model_materials reads them. */
typedef struct {
    f32 ambient[4], colour[4], shine[4];
    f32 power;
} FileColours;

static f32 test_part(TestScene *scene) {
    scene->chance = scene->chance * 1103515245 + 12345;
    return ((scene->chance >> 16) & 0x7FFF) / 32768.0f;
}

static f32 test_between(TestScene *scene, f32 low, f32 high) {
    return low + (high - low) * test_part(scene);
}

static u32 as_bits(f32 value) {
    return *(u32 *)&value;
}

static void set_lights(TestScene *scene, const f32 *middle, f32 size) {
    FLLight light;
    s32 n;
    s32 i;

    for (n = 0; n < 3; n++) {
        flMemset(&light, 0, sizeof(light));
        for (i = 0; i < 3; i++) {
            (&light.diffuse.r)[i] = test_between(scene, 0.0f, 1.3f);
            (&light.ambient.r)[i] = test_between(scene, 0.0f, 0.4f);
            (&light.direction.x)[i] = test_between(scene, -1.0f, 1.0f);
            (&light.position.x)[i] = middle[i] + test_between(scene, -size, size);
        }
        light.Attenuation1 = 1.0f / test_between(scene, 0.2f * size, 2.0f * size);
        flSetRenderState(RS_LIGHT(n), (u32)&light);
    }
}

/* Turned a little and moved a little, so that a blend of two bones is not either of them. */
static void set_bones(TestScene *scene, f32 size) {
    Mat44 m;
    s32 i;

    for (i = 0; i < VIEW_BONES; i++) {
        flmatMakeTrans(&m, test_between(scene, -0.1f, 0.1f) * size, test_between(scene, -0.1f, 0.1f) * size, 0.0f);
        flmatSetXYZ33(&m, test_between(scene, -0.3f, 0.3f), test_between(scene, -0.3f, 0.3f), test_between(scene, -0.3f, 0.3f));
        flSetRenderState(RS_MTX_SLOT(i), (u32)&m);
    }
}

/* From outside, or from inside the mesh, where many triangles cross the edge of the view. */
static void set_camera(TestScene *scene, const f32 *middle, f32 size) {
    f32 away = scene->inside ? 0.3f * size : 2.5f * size;
    s32 i;

    Camera_SetDefaults();
    gCamera.fov = test_between(scene, 25.0f, 60.0f);
    for (i = 0; i < 3; i++) {
        (&gCamera.pos.x)[i] = middle[i] + test_between(scene, -away, away);
        (&gCamera.target.x)[i] = middle[i] + test_between(scene, -0.2f, 0.2f) * size;
    }
    Camera_SendToRenderer();
}

static void find_middle(const MeshDesc *mesh, f32 *middle, f32 *size) {
    f32 low[3], high[3];
    s32 stride = mesh->format & MESH_FORMAT_SKIN ? sizeof(MeshVtxSkin) : sizeof(MeshVtxTex);
    s32 i;
    s32 k;

    for (i = 0; i < mesh->vertCount; i++) {
        const f32 *place = (const f32 *)(mesh->verts + i * stride);
        for (k = 0; k < 3; k++) {
            if (i == 0 || place[k] < low[k]) {
                low[k] = place[k];
            }
            if (i == 0 || place[k] > high[k]) {
                high[k] = place[k];
            }
        }
    }
    *size = 1.0f;
    for (k = 0; k < 3; k++) {
        middle[k] = (low[k] + high[k]) / 2.0f;
        if (high[k] - low[k] > *size) {
            *size = high[k] - low[k];
        }
    }
}

static void set_materials(void *model, u32 mesh) {
    s32 list[32];
    s32 count = plAMOGetMaterialListNum(model, mesh);
    s32 i;
    s32 k;

    plAMOGetMaterialList(model, mesh, list);
    for (i = 0; i < count; i++) {
        FileColours *from = plAMOGetMaterialData(model, list[i]);
        ModelMat material;

        flMemset(&material, 0, sizeof(material));
        for (k = 0; k < 4; k++) {
            (material.rgb)[k] = from->colour[k];
            material.ambient[k] = from->ambient[k];
        }
        flSetRenderState(RS_MATERIAL(i), (u32)&material);
    }
}

void Test_DrawMesh(TestScene *scene, void *model, u32 mesh_number) {
    u32 settings[20];
    f32 middle[3];
    f32 size;
    f32 start;
    ModelPart part;
    MeshDesc mesh;
    Mat44 slide;
    s32 clay;

    scene->program = -1;
    gOptions.workMemory = scene->work_memory;
    set_materials(model, mesh_number);
    if (plAMOGetModelAttribute(settings, model, mesh_number) >= 0) {
        write_part_render_commands(settings, &part);
        scene->settings = flSystemRenderState;
    } else {
        flSystemRenderState = scene->settings;
    }
    if (plAMOCreateClayFromImage(&mesh, model, mesh_number) == 0) {
        return;
    }
    find_middle(&mesh, middle, &size);
    clay = flCreateClayHandle(&mesh, NO_COPY);
    if (clay == 0) {
        return;
    }
    set_camera(scene, middle, size);
    set_lights(scene, middle, size);
    set_bones(scene, size);
    start = test_between(scene, 0.0f, 2.0f * size);
    flSetRenderState(RS_FOG_NEAR, as_bits(start));
    flSetRenderState(RS_FOG_FAR, as_bits(start + test_between(scene, 0.5f, 4.0f) * size));
    flSetRenderState(RS_COLOR, 0xFF000000 | (u32)(test_part(scene) * 0xFFFFFF));
    flSetRenderState(RS_COLOR2, test_part(scene) < 0.5f ? WHITE : (u32)(test_part(scene) * 32767.0f) * 131071);
    flmatMakeTrans(&slide, test_part(scene), test_part(scene), 0.0f);
    flmatSetXYZ33(&slide, 0.0f, 0.0f, test_part(scene));
    flSetRenderState(RS_UV_MTX, (u32)&slide);

    scene->program = gClays[clay - 1].micro_code_no;
    flPS2SystemTmpBuffFlush();
    flExecuteClay(clay, 0);
    flReleaseClayHandle(clay);
}
