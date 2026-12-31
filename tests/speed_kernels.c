// Four pieces of work like the game's, for tests/speed.c. Built twice from this one source: the ordinary way with 8-byte
// pointers, and through tools/lower with 4-byte ones. Each works in one block of memory that `arena` points to.
typedef struct Node {
    struct Node *next;
    struct Node *child;
    void *owner;
    int kind;
    float local[4][4];
    float world[4][4];
} Node;
typedef struct Link {
    struct Link *next, *before;
    int value;
    void *data;
} Link;
typedef struct Cell {
    unsigned short *list;
    int count;
} Cell;

enum { NODES = 256, LINKS = 1 << 18, SMALL_LINKS = 512, CELLS = 4096, BYTES = 1 << 16 };
typedef struct Arena {
    Node nodes[NODES];
    Link small[SMALL_LINKS];
    Link links[LINKS];
    Cell cells[CELLS];
    unsigned short lists[CELLS * 8];
    unsigned char from[BYTES], to[BYTES];
} Arena;

int speed_arena_size(void) { return sizeof(Arena); }

static void shuffle(Link *links, int count) {
    unsigned seed = 1;
    int i;
    for (i = 0; i < count; i++) links[i].value = i;
    for (i = count - 1; i > 0; i--) {
        int k, t;
        seed = seed * 1103515245u + 12345u;
        k = (seed >> 8) % (unsigned)(i + 1);
        t = links[i].value; links[i].value = links[k].value; links[k].value = t;
    }
    for (i = 0; i < count; i++) links[links[i].value].next = &links[links[(i + 1) % count].value];
}

void speed_setup(Arena *a) {
    int i, j;
    for (i = 0; i < NODES; i++) {
        Node *n = &a->nodes[i];
        n->next = i % 4 != 3 && i + 1 < NODES ? n + 1 : 0;
        n->child = i * 4 + 4 < NODES ? &a->nodes[i * 4 + 4] : 0;
        for (j = 0; j < 16; j++) n->local[j / 4][j % 4] = n->world[j / 4][j % 4] = j % 5 == 0 ? 1.0f : 0.001f * j;
    }
    shuffle(a->small, SMALL_LINKS);
    shuffle(a->links, LINKS);
    for (i = 0; i < CELLS; i++) {
        a->cells[i].list = &a->lists[i * 8];
        a->cells[i].count = i % 8;
    }
    for (i = 0; i < CELLS * 8; i++) a->lists[i] = i * 7;
    for (i = 0; i < BYTES; i++) a->from[i] = i * i >> 3;
}

static int walk(Link *l, int steps) {
    int sum = 0;
    while (steps--) {
        sum += l->value;
        l = l->next;
    }
    return sum;
}
int speed_list_in_cache(Arena *a, int rounds) { return walk(a->small, rounds * 1000); }
int speed_list_in_memory(Arena *a, int rounds) { return walk(a->links, rounds * 1000); }

// A model's bones: each one's matrix times its parent's, then its children.
static void pose(Node *n, float parent[4][4]) {
    int i, j;
    for (; n; n = n->next) {
        for (i = 0; i < 4; i++)
            for (j = 0; j < 4; j++)
                n->world[i][j] = n->local[i][0] * parent[0][j] + n->local[i][1] * parent[1][j] +
                                 n->local[i][2] * parent[2][j] + n->local[i][3] * parent[3][j];
        if (n->child) pose(n->child, n->world);
    }
}
int speed_bones(Arena *a, int rounds) {
    while (rounds--) pose(a->nodes[0].child, a->nodes[0].local);
    return (int)(a->nodes[NODES - 1].world[0][0] * 1000.0f);
}

// The wall grid: a pointer in each cell to a list of numbers.
int speed_grid(Arena *a, int rounds) {
    int sum = 0, i, k;
    while (rounds--)
        for (i = 0; i < CELLS; i++) {
            Cell *c = &a->cells[(i * 67) & (CELLS - 1)];
            for (k = 0; k < c->count; k++) sum += c->list[k] ^ rounds;
        }
    return sum;
}

// Unpacking: byte by byte, copying from what was just written.
int speed_unpack(Arena *a, int rounds) {
    unsigned char *to = a->to, *end;
    while (rounds--) {
        unsigned char *from = a->from;
        to = a->to;
        end = to + BYTES - 64;
        while (to < end) {
            int run = *from & 15, back = (from[1] & 31) + 1;
            if (to - a->to < back) back = 0;
            while (run--) { *to = back ? to[-back] : *from; to++; }
            *to++ = *from++;
        }
    }
    return to[-5];
}
