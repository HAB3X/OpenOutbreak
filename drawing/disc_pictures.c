#include "disc_pictures.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/port.h"
#include "decode.h"

enum { MOST_KEPT = 96, FILE_HEAD = 16, ROOMY_HEAD = 128 };

static void *memory(size_t size) {
    void *room = calloc(size, 1);
    if (!room)
        stop_program("no memory for a picture of the disc");
    return room;
}

Picture picture_new(int32_t width, int32_t height) { return (Picture){width, height, memory((size_t)(width * height) * 4)}; }

void picture_free(Picture *picture) {
    free(picture->dots);
    *picture = (Picture){0};
}

static uint8_t *read_file(const char *name, uint32_t *size) {
    DiscFile all, archive, file;
    if (!disc_find("NETBIO00.DAT", &all) || ((!disc_find_member(all, "romdata.afs", &archive) || !disc_find_member(archive, name, &file)) &&
                                             (!disc_find_member(all, "rfff.afs", &archive) || !disc_find_member(archive, name, &file))))   // the lobby's
        stop_program("the disc has no %s", name);
    uint32_t sectors = (file.size + SECTOR - 1) / SECTOR;
    uint8_t *bytes = memory((size_t)sectors * SECTOR);
    disc_read(file.sector, sectors, bytes);
    *size = file.size;
    return bytes;
}

// The game's packing, in words of 16 bits: one word says of each of the next 16 whether it is plain (0). The others copy: 5 bits how
// many words, 11 bits from how far back, 0 back for zeros. A count of 0 stands before a longer one; 0 and 0 are the end.
static uint8_t *unpack(const uint8_t *bytes, uint32_t size, uint32_t *unpacked_size) {
    uint32_t count = size / 2, at = 0, made = 0, room = 1 << 20;
    uint16_t *words = memory(size), *out = memory(room * sizeof *out);
    memcpy(words, bytes, count * 2ul);
    for (uint32_t kinds = 0, left = 0; at < count; left--) {
        if (!left) {
            kinds = words[at++];
            left = 16;
        }
        bool copies = kinds >> (left - 1) & 1;
        if (at >= count)
            break;
        uint16_t word = words[at++];
        uint32_t times = copies ? word >> 11 : 1, back = copies ? word & 0x7FF : 0;
        if (copies && !times) {
            times = at < count ? words[at++] : 0;
            if (!times && !back)
                break;
        }
        if (back > made)
            stop_program("a packed picture of the disc is damaged");
        while (made + times > room) {
            out = realloc(out, (room *= 2) * sizeof *out);
            if (!out)
                stop_program("no memory for a picture of the disc");
        }
        for (; times; times--, made++)
            out[made] = copies ? (back ? out[made - back] : 0) : word;
    }
    free(words);
    *unpacked_size = made * 2;
    return (uint8_t *)out;
}

static uint32_t half(const uint8_t *at) { return at[0] | (uint32_t)at[1] << 8; }
static uint32_t whole(const uint8_t *at) { return half(at) | half(at + 2) << 16; }

// The picture with this number among a file's TIM2 parts, which stand one after another.
static Picture find_picture(const char *name, const uint8_t *bytes, uint32_t size, int32_t wanted) {
    static const TextureFormat formats[] = {[1] = FORMAT_16, [2] = FORMAT_24, [3] = FORMAT_32, [4] = FORMAT_4, [5] = FORMAT_8};
    for (uint32_t at = 0; at + FILE_HEAD <= size;) {
        if (memcmp(bytes + at, "TIM2", 4) != 0) {
            at += 16;
            continue;
        }
        uint32_t pictures = half(bytes + at + 6);
        at += bytes[at + 5] ? ROOMY_HEAD : FILE_HEAD;
        for (; pictures && at + 48 <= size; pictures--, wanted--) {
            const uint8_t *head = bytes + at;
            uint32_t dots_size = whole(head + 8), dots = at + half(head + 12);
            int32_t width = (int32_t)half(head + 20), height = (int32_t)half(head + 22);
            if (!wanted) {
                if (head[19] < 1 || head[19] > 5 || dots + dots_size + whole(head + 4) > size ||
                    texture_bytes((int32_t)formats[head[19]], width, height) > dots_size)
                    break;
                Picture picture = picture_new(width, height);
                decode_texture((int32_t)formats[head[19]], bytes + dots, (uint32_t)(width * height), FORMAT_32, bytes + dots + dots_size, picture.dots);
                return picture;
            }
            at += whole(head);
        }
    }
    stop_program("%s has not the pictures expected", name);
}

static uint8_t *unpacked_file(uint8_t *bytes, uint32_t *size) {
    if (memcmp(bytes, "TIM2", 4) == 0)
        return bytes;
    uint8_t *unpacked = unpack(bytes, *size, size);
    free(bytes);
    return unpacked;
}

// File 2 packs each picture by itself. In front stand a mark, how many there are, and of each its place and size.
static bool is_list(const uint8_t *bytes) { return memcmp(bytes, "MOMO", 4) == 0; }

static uint8_t *picture_of_list(const char *name, const uint8_t *bytes, uint32_t *size, int32_t wanted) {
    if ((uint32_t)wanted >= whole(bytes + 4))
        stop_program("%s has not the pictures expected", name);
    const uint8_t *entry = bytes + 8 + wanted * 8;
    uint32_t place = whole(entry), length = whole(entry + 4);
    if (place > *size || length > *size - place)
        stop_program("%s is damaged", name);
    uint8_t *own = memory(length);
    memcpy(own, bytes + place, length);
    *size = length;
    return unpacked_file(own, size);
}

int32_t number_on_disc(const char *file, int32_t number) {
    for (uint32_t i = 0; i < picture_place_count; i++)
        if (picture_places[i].file1 == number && strcmp(picture_places[i].file, file) == 0)
            return picture_places[i].here;
    return number;
}

const Picture *disc_picture(const char *file, int32_t number) {
    static struct { char name[40]; Picture picture; } kept[MOST_KEPT];
    char name[40];
    snprintf(name, sizeof name, "%s %d", file, number);
    unsigned i = 0;
    for (; i < MOST_KEPT && kept[i].name[0]; i++)
        if (strcmp(kept[i].name, name) == 0)
            return &kept[i].picture;
    if (i == MOST_KEPT)
        stop_program("over %d pictures of the disc are used for our own pages and words", MOST_KEPT);
    uint32_t size;
    uint8_t *bytes = read_file(file, &size);
    int32_t at = number;
    if (is_list(bytes)) {
        uint8_t *list = bytes;
        bytes = picture_of_list(file, list, &size, at);
        free(list);
        at = 0;
    } else {
        bytes = unpacked_file(bytes, &size);
    }
    kept[i].picture = find_picture(file, bytes, size, at);
    memcpy(kept[i].name, name, sizeof name);
    free(bytes);
    return &kept[i].picture;
}

const uint8_t *disc_letters(void) {
    static uint8_t *letters;
    uint32_t size;
    if (!letters)
        letters = read_file(game_letters_file, &size);
    return letters;
}
