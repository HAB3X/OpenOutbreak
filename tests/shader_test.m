// shader-test SHADER OURS: the mesh shader's corners, done by this Mac's graphics card, against drawing/mesh_programs.c, which
// tests/programs_test.c compares with the original. SHADER is tests/shaders/corners.comp as Metal takes it. OURS is what
// tests/meshes/meshes_test.c writes: the port's list of draws for meshes of the disc. Only corners of triangles that are drawn whole
// count: the others never reach the screen from the shader.
#import <Metal/Metal.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../drawing/mesh_block.h"

enum { AT_ONCE = 64, NUMBERS = 0x80 };                       // corners.comp does this many corners in one go
enum { PLACE_BONES, PLACE_BLOCK, PLACE_VERTICES, PLACE_ANSWERS };   // the converter numbers them so

typedef struct Answer { float screen[4], clip[4], colour[4], texture[2], fog, unused; } Answer;
_Static_assert(sizeof(MeshVertex) == 80 && sizeof(Answer) == 64, "corners.comp has the same records");

typedef struct Compared {
    uint64_t draws, corners, triangles, judged, colours_apart;
    double place, depth, texture, fog;
    int32_t colour;
} Compared;
static Compared totals[NUMBERS];

// What a graphics card may do differently: it need not round the last digit as a processor does.
static const double MOST_PLACE = 1.0 / 16, MOST_DEPTH = 1024, MOST_TEXTURE = 1.0 / 1024, MOST_FOG = 1.0 / 8;
enum { MOST_COLOUR = 1 };
// A triangle seen exactly from the side, or with a corner exactly on the edge, may go either way: 5 of the disc's 3.3 million do, 4 of them in
// one part, where our C with a PC's rounding differs from the original in as many.
enum { MOST_JUDGED = 4 };

_Noreturn static void stop(const char *why) {
    fprintf(stderr, "shader-test: %s\n", why);
    exit(2);
}

static void widen(double *most, double value) {
    if (!(value <= *most))                                  // also when it is no number
        *most = value;
}

static void compare_corner(Compared *t, const ShadedCorner *ours, const Answer *theirs, const float size[2]) {
    t->corners++;
    for (int i = 0; i < 2; i++) {
        widen(&t->place, fabs((double)theirs->screen[i] / theirs->screen[3] - (double)ours->screen[i] / ours->screen[3]));
        widen(&t->texture, fabs((double)theirs->texture[i] - ours->texture[i]) / size[i]);
    }
    widen(&t->depth, fabs((double)theirs->screen[2] / theirs->screen[3] - (double)ours->screen[2] / ours->screen[3]));
    widen(&t->fog, fabs((double)theirs->fog - ours->fog));
    for (int i = 0; i < 4; i++) {
        int32_t apart = abs((int32_t)theirs->colour[i] - ours->colour[i]);
        t->colours_apart += apart != 0;
        if (apart > t->colour)
            t->colour = apart;
    }
}

static void compare_draw(const GraphicsProgram *program, const MeshConstants *constants, const Bone *bones, const MeshVertex *vertices,
                         const Answer *answers, uint32_t count) {
    Compared *t = &totals[program->number];
    t->draws++;
    for (uint32_t i = 0; i + 2 < count; i += 3) {
        ShadedCorner ours[3], theirs[3];
        float size[2] = {1, 1};                             // a texture that repeats a hundred times has larger numbers
        for (int k = 0; k < 3; k++) {
            const Answer *a = &answers[i + (uint32_t)k];
            shade_corner(program, constants, bones, &vertices[i + (uint32_t)k], &ours[k]);
            theirs[k] = ours[k];
            memcpy(theirs[k].screen, a->screen, sizeof a->screen);
            memcpy(theirs[k].clip, a->clip, sizeof a->clip);
            for (int n = 0; n < 2; n++)
                size[n] = fmaxf(size[n], fabsf(ours[k].texture[n]));
        }
        t->triangles++;
        TriangleFate fate = judge_triangle(program, ours);
        if (judge_triangle(program, theirs) != fate) {
            t->judged++;
        } else if (fate == TRIANGLE_KEPT) {
            for (int k = 0; k < 3; k++)
                compare_corner(t, &ours[k], &answers[i + (uint32_t)k], size);
        }
    }
}

static bool report(void) {
    bool good = true;
    int shown = 0;
    for (int n = 0; n < NUMBERS; n++) {
        const Compared *t = &totals[n];
        if (!t->draws)
            continue;
        bool fine = t->place <= MOST_PLACE && t->depth <= MOST_DEPTH && t->texture <= MOST_TEXTURE && t->fog <= MOST_FOG &&
                    t->colour <= MOST_COLOUR && t->judged <= MOST_JUDGED;
        printf("  shader %02X: %llu draws, %llu triangles, %llu judged differently; %llu corners; most apart: place %.4f dots, texture %.2g, "
               "depth %.1f, colour %d of 128 (%.3f%% of values), fog %.4f of 255%s\n", n, t->draws, t->triangles, t->judged, t->corners, t->place,
               t->texture, t->depth, t->colour, t->corners ? 25.0 * (double)t->colours_apart / (double)t->corners : 0, t->fog, fine ? "" : "  TOO FAR");
        good &= fine;
        shown++;
    }
    return good && shown;
}

int main(int count, char **arguments) {
    @autoreleasepool {
        if (count != 3)
            stop("SHADER OURS");
        NSError *error = nil;
        NSString *text = [NSString stringWithContentsOfFile:@(arguments[1]) encoding:NSUTF8StringEncoding error:&error];
        NSData *ours = [NSData dataWithContentsOfFile:@(arguments[2])];
        id<MTLDevice> card = MTLCreateSystemDefaultDevice();
        id<MTLLibrary> library = text ? [card newLibraryWithSource:text options:nil error:&error] : nil;       // as drawing/metal.m does
        id<MTLFunction> function = [library newFunctionWithName:@"main0"];
        id<MTLComputePipelineState> work = function ? [card newComputePipelineStateWithFunction:function error:&error] : nil;
        id<MTLCommandQueue> queue = [card newCommandQueue];
        if (!work || !ours)
            stop(error ? error.localizedDescription.UTF8String : "a file cannot be read");
        const uint32_t *at = ours.bytes, *end = at + ours.length / 4;
        while (at < end) {
            const GraphicsProgram *program = graphics_program(at[0]);
            const uint32_t *mesh_end = at + 2 + at[1];
            if (!program || mesh_end > end)
                stop("the list of draws is not as it should be");
            for (at += 2; at < mesh_end;) {
                @autoreleasepool {
                    MeshBlock block = {.lights = program->lights, .rules = mesh_rules(program)};
                    static Bone bones[BONES];
                    memcpy(&block.constants, at, sizeof block.constants);
                    at += sizeof block.constants / 4;
                    if (program->bones) {
                        memcpy(bones, at, sizeof bones);
                        at += sizeof bones / 4;
                    }
                    uint32_t corners = *at++, groups = (corners + AT_ONCE - 1) / AT_ONCE;
                    const MeshVertex *vertices = (const MeshVertex *)(const void *)at;
                    at += corners * (sizeof *vertices / 4);
                    if (!corners)
                        continue;
                    id<MTLBuffer> in = [card newBufferWithLength:groups * AT_ONCE * sizeof(MeshVertex) options:MTLResourceStorageModeShared];
                    id<MTLBuffer> out = [card newBufferWithLength:groups * AT_ONCE * sizeof(Answer) options:MTLResourceStorageModeShared];
                    memcpy(in.contents, vertices, corners * sizeof *vertices);
                    id<MTLCommandBuffer> commands = [queue commandBuffer];
                    id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
                    [encoder setComputePipelineState:work];
                    [encoder setBuffer:[card newBufferWithBytes:bones length:sizeof bones options:0] offset:0 atIndex:PLACE_BONES];
                    [encoder setBytes:&block length:sizeof block atIndex:PLACE_BLOCK];
                    [encoder setBuffer:in offset:0 atIndex:PLACE_VERTICES];
                    [encoder setBuffer:out offset:0 atIndex:PLACE_ANSWERS];
                    [encoder dispatchThreadgroups:MTLSizeMake(groups, 1, 1) threadsPerThreadgroup:MTLSizeMake(AT_ONCE, 1, 1)];
                    [encoder endEncoding];
                    [commands commit];
                    [commands waitUntilCompleted];
                    if (commands.status != MTLCommandBufferStatusCompleted)
                        stop("the graphics card did not finish");
                    compare_draw(program, &block.constants, bones, vertices, out.contents, corners);
                }
            }
        }
    }
    return !report();
}
