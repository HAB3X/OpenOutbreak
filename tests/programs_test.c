// programs-test SENT CAME OURS: what the game sends its graphics programs (tests/meshes/), and what the original programs make of it
// (tests/original_programs), against drawing/mesh_programs.c. OURS is the port's own list of draws for the same meshes (drawing/meshes.c):
// it must have the same constants, and the same corners in the same triangles, as what the game sends. Every corner is compared: place, colour, place in the texture, fog, and whether
// its triangle is drawn. The sums are done twice: cutting off what does not fit, as the PS2 does, and rounding, as a PC does.
#include "../drawing/mesh_programs.h"

#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    ROW = 4,                                            // words
    CODE_NOP = 0, CODE_CYCLE = 1, CODE_OFFSET = 2, CODE_BASE = 3, CODE_FLUSH_FIRST = 0x10, CODE_FLUSH_LAST = 0x13, CODE_START = 0x15,
    CODE_GO_ON = 0x17, CODE_PROGRAM = 0x4A, CODE_DIRECT = 0x50, CODE_ROWS = 0x6C,
    TO_BUFFER = 1 << 15,                                // of rows: they go to the buffer in turn, not to a fixed place
    NOT_DRAWN = 0x8000,                                 // a corner whose triangle is left out
    CORNER_ROWS = 3, HELD = 2,                          // the original sends the last two corners of a batch again with the next
    MOST_CORNERS_IN_BATCH = 512, NUMBERS = 0x80,
};

typedef struct Compared {
    uint64_t corners, triangles, cuts, unlike;
    uint64_t judged;                                    // triangles kept, left out or cut by one and not by the other
    double place, texture, depth;                       // the largest difference: dots, texture widths, parts of the depth
    double place_of_cut;                                // the same for the new corners of a cut triangle
    int32_t colour, fog;
    uint64_t colours_apart;
} Compared;

static Compared totals[2][NUMBERS];
static int way;                                         // 0: cutting off, 1: rounding
static uint64_t failures;
static uint64_t fourth_bones;                           // corners that program 10's other fault would put in the wrong place

typedef struct Mesh {
    const GraphicsProgram *program;
    MeshConstants constants;
    Bone bones[BONES];
    ShadedCorner last[3];
    MeshVertex vertices[3];                             // the same corners as they were sent
    float texture_kept[3][2];                           // program 10's own record of the last three places in the texture
} Mesh;

static const uint32_t *our_place;                            // where the comparison is in OURS
static const Bone *our_bones;
static uint32_t ours_left;                              // corners of the present draw
static uint64_t ours_apart;

typedef struct Packets { const uint32_t *next; uint32_t left; } Packets;

_Noreturn static void stop(const char *why) {
    fprintf(stderr, "programs-test: %s\n", why);
    exit(2);
}

static uint32_t *read_file(const char *name, size_t *words) {
    FILE *file = fopen(name, "rb");
    if (!file || fseek(file, 0, SEEK_END) != 0)
        stop("a file cannot be read");
    long size = ftell(file);
    rewind(file);
    uint32_t *data = malloc((size_t)size + 1);
    if (!data || fread(data, 1, (size_t)size, file) != (size_t)size)
        stop("a file cannot be read");
    fclose(file);
    *words = (size_t)size / 4;
    return data;
}

static float number(uint32_t bits) {
    float value;
    memcpy(&value, &bits, 4);
    return value;
}

static const uint32_t *next_packet(Packets *packets, uint32_t *rows) {
    if (packets->left == 0)
        stop("the original sent fewer packets than expected");
    packets->left--;
    *rows = *packets->next;
    const uint32_t *data = packets->next + 1;
    packets->next = data + *rows * ROW;
    return data;
}

// Before each cut triangle the original sends an empty packet, which makes the chip finish the one before.
static bool cut_comes(const Packets *packets) { return packets->left > 0 && *packets->next == 1; }

static int32_t whole(float value) {
    return value >= 2147483648.0f ? INT32_MAX : value <= -2147483648.0f ? INT32_MIN : (int32_t)value;
}

static void larger(double *most, double value) {
    if (value > *most)
        *most = value;
}

// One corner as the graphics chip gets it: texture place / w and 1 / w, then the colour, then the place in 1/16 dots with the fog.
static void compare_corner(const GraphicsProgram *program, const ShadedCorner *ours, const uint32_t *theirs, bool of_cut) {
    Compared *total = &totals[way][program->number];
    float part = 1.0f / ours->screen[3];
    total->corners++;
    bool same = true;
    for (int i = 0; i < 2; i++) {
        float texture = ours->texture[i] * part;
        double apart = fabs((double)texture - number(theirs[i])) / fabs((double)number(theirs[2]));
        larger(&total->texture, apart);
        same &= texture == number(theirs[i]);
    }
    same &= part == number(theirs[2]);
    for (int i = 0; i < 4; i++) {
        int32_t apart = abs(ours->colour[i] - (int32_t)theirs[4 + i]);
        total->colour = apart > total->colour ? apart : total->colour;
        total->colours_apart += apart != 0;
        same &= apart == 0;
    }
    for (int i = 0; i < 3; i++) {
        int32_t apart = abs(whole(ours->screen[i] * part * 16.0f) - (int32_t)theirs[8 + i]);
        larger(i == 2 ? &total->depth : of_cut ? &total->place_of_cut : &total->place, apart / 16.0);
        same &= apart == 0;
    }
    if (program->fog) {
        int32_t apart = abs((whole(ours->fog * 16.0f) & 0xFF0) - (int32_t)(theirs[11] & 0xFF0)) >> 4;
        total->fog = apart > total->fog ? apart : total->fog;
        same &= whole(ours->fog * 16.0f) == (int32_t)(theirs[11] & 0x7FFF);
    }
    total->unlike += !same;
}

// Program 10 has a fault of its own: after a corner that lies between bones it does not move its record of the corner before up, so a
// cut triangle gets an old corner's place in the texture. Ours does it right; the fault is made here, to show that nothing else differs.
static void keep_texture_as_program_10(Mesh *mesh, bool blended) {
    float(*kept)[2] = mesh->texture_kept;
    memcpy(kept[0], kept[1], sizeof kept[0]);
    if (!blended)
        memcpy(kept[1], kept[2], sizeof kept[1]);
    memcpy(kept[2], mesh->last[2].texture, sizeof kept[2]);
}

static void compare_cut(const Mesh *mesh, Packets *packets) {
    ShadedCorner cut[MOST_CORNERS], corners[3];
    memcpy(corners, mesh->last, sizeof corners);
    if (mesh->program->number == 0x10)
        for (int i = 0; i < 3; i++)
            memcpy(corners[i].texture, mesh->texture_kept[i], sizeof corners[i].texture);
    int32_t count = cut_triangle(mesh->program, &mesh->constants, corners, cut);
    Compared *total = &totals[way][mesh->program->number];
    if (count == 0)
        return;
    if (!cut_comes(packets)) {
        total->judged++;
        return;
    }
    uint32_t rows;
    next_packet(packets, &rows);
    const uint32_t *theirs = next_packet(packets, &rows);
    total->cuts++;
    if ((theirs[0] & 0x7FFF) != (uint32_t)count) {
        total->judged++;
        return;
    }
    for (int32_t i = 0; i < count; i++) {
        compare_corner(mesh->program, &cut[i], theirs + ROW + CORNER_ROWS * ROW * i, true);
    }
}

static bool has_facing(const GraphicsProgram *program) { return program->lights >= LIGHTS_THREE_FAR; }
static bool has_colour(const GraphicsProgram *program) { return program->lights == LIGHTS_NONE || program->lights == LIGHTS_ONE_NEAR; }

// The rows of one corner, in the order the game's C writes them: place, then what the program needs of facing, colour, texture, bones.
static MeshVertex read_vertex(const GraphicsProgram *program, const uint32_t *rows, uint32_t kind, bool *starts) {
    MeshVertex vertex = {.turn = 1};
    const float *place = (const float *)rows;
    memcpy(vertex.place, place, sizeof vertex.place);
    *starts = rows[3] != 0;
    rows += ROW;
    if (has_facing(program)) {
        memcpy(vertex.facing, rows, sizeof vertex.facing);
        vertex.turn = number(rows[3]);
        rows += ROW;
    }
    if (has_colour(program)) {
        memcpy(vertex.colour, rows, sizeof vertex.colour);
        rows += ROW;
    }
    memcpy(vertex.texture, rows, sizeof vertex.texture);
    rows += ROW;
    if (program->bones) {
        vertex.blended = kind == 2;
        for (int i = 0; i < (vertex.blended ? 4 : 1); i++) {
            vertex.bones[i] = (uint8_t)((rows[i] - (uint32_t)program->light - 10) / 4);
            vertex.weights[i] = number(rows[ROW + i]);
        }
    }
    return vertex;
}

static uint32_t vertex_rows(const GraphicsProgram *program) {
    return 2u + has_facing(program) + has_colour(program) + 2u * program->bones;
}

// The next draw of our list, which has the material that the game just sent.
static void next_of_ours(Mesh *mesh, bool with_colours) {
    MeshConstants constants;
    if (ours_left)
        stop("our list has more triangles than the game sends");
    memcpy(&constants, our_place, sizeof constants);
    our_place += sizeof constants / 4;
    if (!with_colours) {                                // the game sends none to a program that takes none
        memcpy(mesh->constants.material, constants.material, sizeof constants.material);
        memcpy(mesh->constants.material_ambient, constants.material_ambient, sizeof constants.material_ambient);
    }
    ours_apart += memcmp(&constants, &mesh->constants, sizeof constants) != 0;
    if (mesh->program->bones) {
        our_bones = (const Bone *)our_place;
        our_place += BONES * sizeof(Bone) / 4;
    }
    ours_left = *our_place++;
}

static void compare_with_ours(const Mesh *mesh, const MeshVertex corners[3]) {
    if (ours_left < 3)
        stop("our list has fewer triangles than the game sends");
    for (int i = 0; i < 3; i++, our_place += sizeof *corners / 4) {
        MeshVertex vertex;
        memcpy(&vertex, our_place, sizeof vertex);
        if (!has_facing(mesh->program)) {               // the game leaves out what the program does not take
            vertex.turn = 1;
            memset(vertex.facing, 0, sizeof vertex.facing);
        }
        if (!has_colour(mesh->program))
            memset(vertex.colour, 0, sizeof vertex.colour);
        if (mesh->program->bones && !vertex.blended)
            vertex.weights[0] = corners[i].weights[0];  // nobody looks at it: the game sends 100, we keep 1
        vertex.part = corners[i].part;                  // of the texture: ours alone, tests/drawing_test.c has it
        ours_apart += memcmp(&vertex, &corners[i], sizeof vertex) != 0;
        for (int k = 0; mesh->program->bones && k < (vertex.blended ? 4 : 1); k++)
            ours_apart += memcmp(&our_bones[vertex.bones[k]], &mesh->bones[vertex.bones[k]], sizeof(Bone)) != 0;
    }
    ours_left -= 3;
}

static void compare_batch(Mesh *mesh, const uint32_t *batch, Packets *packets) {
    static ShadedCorner corners[MOST_CORNERS_IN_BATCH];
    static bool drawn[MOST_CORNERS_IN_BATCH];
    const GraphicsProgram *program = mesh->program;
    uint32_t count = batch[ROW] & 0x7FFF, stride = vertex_rows(program) * ROW;
    if (count > MOST_CORNERS_IN_BATCH)
        stop("a batch is too long");
    for (uint32_t i = 0; i < count; i++) {
        bool starts;
        MeshVertex vertex = read_vertex(program, batch + 2 * ROW + stride * i, batch[0], &starts);
        shade_corner(program, &mesh->constants, mesh->bones, &vertex, &corners[i]);
        mesh->last[0] = mesh->last[1];
        mesh->last[1] = mesh->last[2];
        mesh->last[2] = corners[i];
        mesh->vertices[0] = mesh->vertices[1];
        mesh->vertices[1] = mesh->vertices[2];
        mesh->vertices[2] = vertex;
        if (!starts && way == 0)
            compare_with_ours(mesh, mesh->vertices);
        keep_texture_as_program_10(mesh, vertex.blended);
        if (program->number == 0x10 && i > 0 && vertex.blended && vertex.weights[3] != 0)
            fourth_bones++;
        TriangleFate fate = starts ? TRIANGLE_DROPPED : judge_triangle(program, mesh->last);
        drawn[i] = fate == TRIANGLE_KEPT;
        totals[way][program->number].triangles += !starts;
        if (fate == TRIANGLE_CUT)
            compare_cut(mesh, packets);
    }
    uint32_t rows;
    for (; cut_comes(packets); totals[way][program->number].judged++) {
        next_packet(packets, &rows);
        next_packet(packets, &rows);
    }
    const uint32_t *theirs = next_packet(packets, &rows);
    if (rows != 1 + CORNER_ROWS * (count + HELD))
        stop("a batch of the original's has another length");
    theirs += ROW * (1 + CORNER_ROWS * HELD);
    for (uint32_t i = 0; i < count; i++, theirs += CORNER_ROWS * ROW) {
        if (drawn[i] != !(theirs[11] & NOT_DRAWN)) {
            // On the edge of the view, or seen exactly from the side, the last digit decides: with a PC's rounding that may go another way.
            totals[way][program->number].judged++;
        }
        // A corner outside the view belongs to no triangle that is kept.
        bool used = drawn[i] || (i + 1 < count && drawn[i + 1]) || (i + 2 < count && drawn[i + 2]);
        if (used)
            compare_corner(program, &corners[i], theirs, false);
    }
}

static void compare_material(Mesh *mesh, const uint32_t *rows, uint32_t count) {
    uint32_t settings = rows[ROW] & 0x7FFF;
    const uint32_t *colours = rows + (2 + settings) * ROW;
    bool with_colours = count >= 2 + settings + 2;
    if (with_colours) {
        memcpy(mesh->constants.material, colours, sizeof mesh->constants.material);
        memcpy(mesh->constants.material_ambient, colours + ROW, sizeof mesh->constants.material_ambient);
    }
    if (way == 0)
        next_of_ours(mesh, with_colours);
}

// Follows what the PS2's vector processor is told to do with one mesh.
static void compare_mesh(uint32_t number_of_program, const uint32_t *word, const uint32_t *end, Packets *packets) {
    static Mesh mesh;
    mesh.program = graphics_program(number_of_program);
    if (!mesh.program)
        stop("a mesh asks for a program that is not in drawing/mesh_programs.c");
    const uint32_t *batch = NULL;
    uint32_t batch_rows = 0;
    while (word < end) {
        uint32_t code = *word >> 24 & 0x7F, count = *word >> 16 & 0xFF, low = *word & 0xFFFF;
        const uint32_t *data = word + 1;
        if (code == CODE_ROWS) {
            count = count ? count : 256;
            word = data + count * ROW;
            if (low & TO_BUFFER) {
                batch = data;
                batch_rows = count;
            } else {
                static float block[256][ROW];
                memcpy(block, data, count * sizeof block[0]);
                read_constants(mesh.program, (const float(*)[4])block, &mesh.constants, mesh.bones);
            }
        } else if (code == CODE_GO_ON) {
            word = data;
            if (!batch)
                stop("a program goes on without a batch");
            uint32_t rows;
            if (batch[0] == 1 || batch[0] == 2) {
                compare_batch(&mesh, batch, packets);
            } else {
                compare_material(&mesh, batch, batch_rows);
                next_packet(packets, &rows);
            }
        } else if (code == CODE_PROGRAM) {
            word = data + (count ? count : 256) * 2;
        } else if (code == CODE_DIRECT) {
            word = data + (low ? low : 0x10000) * ROW;
        } else if (code <= CODE_BASE || (code >= CODE_FLUSH_FIRST && code <= CODE_FLUSH_LAST) || code == CODE_START) {
            word = data;
        } else {
            fprintf(stderr, "order %08X at word %td\n", *word, end - word);
            stop("an order to the vector processor that this test does not know");
        }
    }
}

static void print_totals(void) {
    static const char *const ways[] = {"cutting off as the PS2 does", "rounding as a PC does"};
    for (int w = 0; w < 2; w++) {
        printf("%s:\n", ways[w]);
        for (int i = 0; i < NUMBERS; i++) {
            const Compared *t = &totals[w][i];
            if (t->corners)
                printf("  %02X: %llu triangles, %llu cut, %llu judged differently; %llu corners, %llu not the same; most apart: "
                       "place %.4f dots (%.4f where cut), texture %.2g, depth %.4f, colour %d of 128 (%.3f%% of values), fog %d of 255\n",
                       i, (unsigned long long)t->triangles, (unsigned long long)t->cuts, (unsigned long long)t->judged,
                       (unsigned long long)t->corners, (unsigned long long)t->unlike, t->place, t->place_of_cut, t->texture, t->depth,
                       t->colour, 100.0 * (double)t->colours_apart / (4.0 * (double)t->corners), t->fog);
            failures += w == 0 && t->unlike + t->judged > 0;
        }
    }
}

int main(int count, char **arguments) {
    if (count != 4)
        stop("usage: programs-test SENT CAME OURS");
    size_t sent_words, came_words, our_words;
    uint32_t *sent = read_file(arguments[1], &sent_words), *came = read_file(arguments[2], &came_words);
    uint32_t *our_list = read_file(arguments[3], &our_words);
    for (way = 0; way < 2; way++) {
        fesetround(way == 0 ? FE_TOWARDZERO : FE_TONEAREST);
        const uint32_t *packets_at = came, *our_record = our_list;
        for (const uint32_t *at = sent; at < sent + sent_words; at += 2 + at[1]) {
            if (way == 0) {
                if (our_record >= our_list + our_words || our_record[0] != at[0])
                    stop("our list has another mesh than the game sends");
                our_place = our_record + 2;
                our_record += 2 + our_record[1];
            }
            Packets packets = {packets_at + 1, *packets_at};
            compare_mesh(at[0], at + 2, at + 2 + at[1], &packets);
            if (packets.left)
                stop("the original sent more packets than expected");
            packets_at = packets.next;
            if (way == 0 && (ours_left || our_place != our_record))
                stop("our list has more triangles than the game sends");
        }
        if (packets_at != came + came_words)
            stop("the original's file is longer than expected");
    }
    fesetround(FE_TONEAREST);
    print_totals();
    printf("our list of draws: %llu differences from what the game sends\n", (unsigned long long)ours_apart);
    if (fourth_bones)
        printf("%llu corners of program 10 follow a fourth bone\n", (unsigned long long)fourth_bones / 2);
    free(sent);
    free(came);
    free(our_list);
    return failures + ours_apart ? 1 : 0;
}
