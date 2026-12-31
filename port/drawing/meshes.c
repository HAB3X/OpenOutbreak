/* The engine's meshes (mesh_packets.c), told to the renderer in place of the PS2's drawing lists. The engine still keeps its record of each
   mesh ("clay"), chooses the graphics program and works out the matrices and lights. */
#include "common.h"
#include "ps2mem.h"
#include "system.h"
#include "capcom/model_2.h"
#include "capcom/fllight.h"
#include "gamedecl.h"
#include "engine_memory_decls.h"
#include "engine_pictures_and_textures_decls.h"
#include "mesh_packets_decls.h"
#include "projection_decls.h"
#include "port/drawing/renderer.h"
#include "port/drawing/meshes.h"

#define CLAY_MAX 640
#define CLAY_MATERIALS_MAX 0x20
#define LIGHTING_MASK 0xF00         /* flSystemRenderState */
#define OPAQUE 128.0f
#define ORDERS 0x20                 /* bytes of orders to the PS2's processor before a block of constants */

extern ModelEntry *gClays;
extern ModelMat gRsMaterials[];
extern u32 flFogColor;
extern FLLight flLIGHT[3];
extern Mat44 flPS2CLIPPROJ;

s32 flPS2ReloadTexture(s32 n, s32 *handles);
s32 Gs_SendTexRegisters(u32 handle);
s32 choose_waiting_texture(u32 handle);         /* settings.c */
s32 flPS2ReleaseSystemMemory(s32 handle);

/* The loaders that ask for it (MODEL_PREBUILT) fix a mesh's materials as it is made; the others take the present ones at each drawing. */
static MaterialColours fixed_colours[CLAY_MAX][CLAY_MATERIALS_MAX];

static MaterialColours present_colours(s32 material) {
    ModelMat *from = &gRsMaterials[material];
    MaterialColours colours;
    s32 i;

    for (i = 0; i < 3; i++) {
        colours.colour[i] = from->rgb[i];
    }
    colours.colour[3] = OPAQUE * from->alpha;
    for (i = 0; i < 4; i++) {
        colours.ambient[i] = from->ambient[i];
    }
    return colours;
}

/* The engine calls this once a mesh has its program and its list of materials. */
void flPS2ConvClayData(MeshDesc *mesh, ModelEntry *entry) {
    MeshSource source;
    s32 i;

    source.mesh = entry - gClays + 1;
    source.program = entry->micro_code_no;
    source.flags = mesh->flags;
    source.form = mesh->format;
    source.strips = (u32)mesh->strips;
    source.strip_count = mesh->count;
    source.corners = (u32)mesh->verts;
    source.corner_count = mesh->vertCount;
    source.light_on_colours = (entry->render_state & LIGHTING_MASK) != 0;
    entry->matrix_use_flag = renderer_mesh_made(&source);
    for (i = 0; i < entry->material_list_num; i++) {
        fixed_colours[source.mesh - 1][i] = present_colours(entry->material_list[i]);
    }
}

/* The PS2's lists for the materials, and the links in them after the engine has moved its memory: there are none here. */
void Model_BuildPartPackets(ModelEntry *entry, s32 count, s32 kind, s32 to, u8 *materials) {
}

void flPS2ClayRetouchMaterialTag(void) {
}

static s32 texture_of(ModelEntry *entry, s32 i) {
    return entry->flag & MODEL_PREBUILT ? entry->material_tex_list[i] : gRsMaterials[entry->material_list[i]].tex;
}

static MeshPlace present_place(void) {
    MeshPlace p;
    s32 i;

    p.slots = (u32)PS2_SPR(0x70003700);
    p.view = (u32)PS2_SPR(0x70003F40);
    p.to_screen = (u32)&flPS2VIEWPROJ;
    p.to_clip = (u32)&flPS2CLIPPROJ;
    for (i = 0; i < 3; i++) {
        p.way[i][0] = -flLIGHT[i].direction.x;
        p.way[i][1] = -flLIGHT[i].direction.y;
        p.way[i][2] = -flLIGHT[i].direction.z;
        p.place[i][0] = flLIGHT[i].position.x;
        p.place[i][1] = flLIGHT[i].position.y;
        p.place[i][2] = flLIGHT[i].position.z;
    }
    return p;
}

/* `waiting`: with textures that wait in the main memory too */
static void draw_mesh(u32 number, s32 waiting) {
    ModelEntry *entry = &gClays[number - 1];
    MeshPart part;
    s32 i;

    part.mesh = number;
    part.constants = (u32)entry->shader_ptr->build(entry, 0, NULL) + ORDERS;
    part.fog_colour = flFogColor;
    part.place = present_place();
    for (i = 0; i < entry->material_list_num; i++) {
        part.material = entry->material_list[i];
        part.colours = entry->flag & MODEL_PREBUILT ? fixed_colours[number - 1][i] : present_colours(part.material);
        part.textured = texture_of(entry, i) != 0 && (waiting ? choose_waiting_texture(texture_of(entry, i)) : Gs_SendTexRegisters(texture_of(entry, i)));
        renderer_mesh_part(&part);
    }
}

/* Every loader of File 1 sets MODEL_NO_COPY, so a mesh is never built again for other settings, as the engine could. */
s32 flExecuteClay(u32 number, s32 unused) {
    ModelEntry *entry = &gClays[number - 1];
    s32 textures[CLAY_MATERIALS_MAX];
    s32 count = 0;
    s32 i;

    if (flPs2State.drawOff != 0) {
        return 1;
    }
    for (i = 0; i < entry->material_list_num; i++) {
        if (texture_of(entry, i) != 0) {
            textures[count++] = texture_of(entry, i);
        }
    }
    flPS2ReloadTexture(count, textures);
    draw_mesh(number, 0);
    return 1;
}

/* A mesh that the game does not know to be drawn. The engine keeps account of the textures in the PS2's graphics memory and has a queue of those on their
   way; neither must hear of this mesh. The renderer reads textures from the game's memory, and is told to look at these again: the game may have
   put another room's there without a word, as it does not use them. */
void draw_mesh_unknown_to_game(u32 number) {
    ModelEntry *entry = &gClays[number - 1];
    s32 i;

    if (flPs2State.drawOff != 0) {
        return;
    }
    for (i = 0; i < entry->material_list_num; i++) {
        if (texture_of(entry, i) & 0xFFFF) {
            renderer_texture_sent(texture_of(entry, i) & 0xFFFF);
        }
    }
    draw_mesh(number, 1);
}

s32 flReleaseClayHandle(u32 number) {
    ModelEntry *entry = &gClays[number - 1];

    if (number == 0 || number > CLAY_MAX || entry->desc == 0) {
        return 0;
    }
    renderer_mesh_freed(number);
    if (entry->mlclay_handle != NULL) {
        flPS2ReleaseSystemMemory((s32)entry->mlclay_handle);
    }
    if (entry->model_handle != NULL) {
        flPS2ReleaseSystemMemory((s32)entry->model_handle);
    }
    flMemset(entry, 0, sizeof(ModelEntry));
    flClayNum--;
    return 1;
}
