"""New item kinds for RE4 weapons in Outbreak File 1: what a kind of its own needs besides the weapon data
re4_weapons_outbreak.py writes (docs/research/re4-weapons.md, "New item kinds", has the evidence for each table).

- a message entry and its name and description records in romdata.afs's itmsg.dat, inside its category's range (the
  status screen, the pick-up message and a third reader, 0x6ACC60, 0x6ACF70 and 0x6ADF64, all find an item's entry by
  searching the range GAME.BIN's 0x6FE508 gives its category; nothing else reads the file: the pointer to it, gp-0x5CB0, is
  read by those three and the loader only), so the entries after it move on by one and the range table with them;
- an item class (a row of the scenario's item0NN.dat, copied into GAME.BIN's 0x716980, room for 129) with its 4 byte
  per-class value (into 0x716770);
- its model: an object of the scenario's OBJSnn.NBD whose root bone's id is the kind;
- items of it placed (bh_items.grown).
"""
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_items  # noqa: E402
import bh_model  # noqa: E402

# itmsg.dat: four bytes, the 4th the entry count (116), then 128 four-byte entries (the 4th byte the kind's number in its category), then the names (0x40
# bytes each, from 0x204) and 0x80 records after each its description
MESSAGE_SLOTS, ENTRIES_AT, RECORDS_AT, RECORD = 128, 4, 0x204, 0x40
CATEGORY_COUNT = 9
FIREARMS = 0


@dataclass(frozen=True)
class Game:
    """Where a disc keeps what the RE4 items change. In its game program (`game_bin`, loaded at `game_bin_address`): the
    attack records (0x20 bytes each), the base damage (s16 by weapon number), a pointer per enemy kind (`enemy_kinds` of
    them) to its percentages, the weapon parameters (0x44 bytes, `parameter_count`), each item category's first kind and
    count (u16 pairs, 9) and its message entries' first index (bytes, then the end), and the combinations table's room
    (halfwords). Its scenarios (their packs r0NN.afs in `scenario_packs`), the pack holding the item messages and icons
    (`romdata`), the pack holding the weapons' sound banks weaponNN.snd (`sounds`), the item class row checked to be a
    known one before an item file is written (`known_class`: its row and kind), where in romdata the item messages and the
    item icons are (`messages`, `icons`: a member, and its MOMO container's entry when they are one of its entries), and
    whether an RE4 weapon gets a weapon number of its own (`own_numbers`: its own attack record, base damage, percentages,
    parameters and sound bank) or keeps the number of the Outbreak weapon it's made like (File 2: its weapon parameter
    table has no free rows; src/guest_weapons.cpp then finds its rules by its kind and lays its damage for each hit), and the
    item kinds of its own the game gives an RE4 weapon instead of File 1's (`kinds`: (File 1's, this game's) pairs, where File
    1's are a kind this game's messages name: File 2 names firearm kinds 0xC and 0xF-0x12)"""
    name: str
    game_bin: str
    game_bin_address: int
    attacks: int
    base_damage: int
    percent_tables: int
    enemy_kinds: int
    parameters: int
    parameter_count: int
    categories: int
    entry_ranges: int
    combos_room: int
    scenarios: tuple
    scenario_packs: str
    romdata: str
    sounds: str
    known_class: tuple
    messages: tuple
    icons: tuple
    own_numbers: bool
    kinds: tuple = ()


# File 1: GAME.BIN at 0x540000; firearms are kinds 0-32, entries 0-23; the combinations' room 0x7177A0 to 0x717B20, where
# other data starts (the bar's 234 halfwords in use); File 1 has 70 enemy kinds (docs/research/other-games.md); Kevin's own
# handgun is class row 0x12, kind 0x190
FILE1 = Game(name="file1", game_bin="/PROG/GAME.BIN", game_bin_address=0x540000, attacks=0x6E7C90, base_damage=0x700090,
             percent_tables=0x707390, enemy_kinds=70, parameters=0x6E5940, parameter_count=0x40, categories=0x6FE4E0,
             entry_ranges=0x6FE508, combos_room=0x1C0, scenarios=(1, 2, 28, 35, 41), scenario_packs="/NETBIO00.DAT",
             romdata="/NETBIO00.DAT/romdata.afs", sounds="/NETBIO01.DAT/adxsnd.afs", known_class=(0x12, 0x190),
             messages=("itmsg.dat", None), icons=("itemicon.img", None), own_numbers=True)
# File 2: BIN/2.DAT at 0x543000; each address matched to File 1's by the code that forms it (docs/mods.md, "RE4 weapons and
# items: File 2"); 72 enemy kinds (the pointer table's length), 0x46 weapon parameter rows, the combinations' room 0x75DD60
# to 0x75E120 (the next address the code forms); its item messages and icons are pit_comn.dat's entries 4 and 3 (the same
# layouts as File 1's itmsg.dat and itemicon.img) and its sound banks weaponNN.snd are romdata's
FILE2 = Game(name="file2", game_bin="/BIN/2.DAT", game_bin_address=0x543000, attacks=0x729490, base_damage=0x740E90,
             percent_tables=0x74BF30, enemy_kinds=72, parameters=0x726F90, parameter_count=0x46, categories=0x73F2F0,
             entry_ranges=0x73F318, combos_room=0x1E0, scenarios=(6, 10, 15, 20, 21, 22, 23, 26, 27, 29, 30, 40),
             scenario_packs="/NETBIO00.DAT", romdata="/NETBIO00.DAT/romdata.afs", sounds="/NETBIO00.DAT/romdata.afs",
             known_class=(0x12, 0x190), messages=("pit_comn.dat", 4), icons=("pit_comn.dat", 3), own_numbers=False,
             kinds=((0xC, 0x16), (0xF, 0x1A), (0x10, 0x1B), (0x11, 0x24), (0x12, 0x25)))
GAMES = {g.name: g for g in (FILE1, FILE2)}


def category_of(categories, kind):
    """(category, the kind's number in it) by the (first kind, count) pairs"""
    for c, (first, count) in enumerate(categories):
        if first <= kind < first + count:
            return c, kind - first
    raise ValueError(f"kind {kind}: in no category")


def read_categories(game, game_bin):
    at = game.categories - game.game_bin_address
    return [struct.unpack_from("<2H", game_bin, at + 4 * c) for c in range(CATEGORY_COUNT)]


def grown_categories(categories, kind):
    """the categories with the one `kind` follows (its first kind + count = kind, the next category's first above it)
    counting it too: the melee category's 20 kinds (100-119) are all named, so the knife is kind 120, the melee count made
    21 (GAME.BIN's 0x6FE4E0 is read only by the three message searches, 0x6ACC74, 0x6ACF84 and 0x6ADFE8)"""
    out = list(categories)
    for c, (first, count) in enumerate(out):
        if first + count == kind and (c + 1 == len(out) or out[c + 1][0] > kind):
            out[c] = (first, count + 1)
            return out
    raise ValueError(f"kind {kind} doesn't follow a category's last kind")


def insert_messages(game, data, game_bin, new, categories):
    """(itmsg.dat bytes, GAME.BIN's entry range bytes): `new` [(kind, like_kind)] each given an entry at the end of its
    category's range, a copy of the like kind's (its first bytes: the icon's number, it seems) with the kind's number; the
    entries, names and descriptions after it moved on by one, the range table with them. Returns also {kind: its index}"""
    data = bytearray(data)
    at = game.entry_ranges - game.game_bin_address
    ranges = list(game_bin[at:at + CATEGORY_COUNT + 1])
    count = data[3]
    entries = [bytes(data[ENTRIES_AT + 4 * i:ENTRIES_AT + 4 * i + 4]) for i in range(MESSAGE_SLOTS)]
    names = [bytes(data[RECORDS_AT + RECORD * i:RECORDS_AT + RECORD * (i + 1)]) for i in range(MESSAGE_SLOTS)]
    texts = [bytes(data[RECORDS_AT + RECORD * (i + MESSAGE_SLOTS):RECORDS_AT + RECORD * (i + MESSAGE_SLOTS + 1)])
             for i in range(MESSAGE_SLOTS)]
    if RECORDS_AT + RECORD * 2 * MESSAGE_SLOTS != len(data):
        raise ValueError(f"itmsg.dat is {len(data)} bytes, not the {RECORDS_AT + RECORD * 2 * MESSAGE_SLOTS} its layout makes")
    placed = {}
    for kind, like in new:
        c, number = category_of(categories, kind)
        lc, like_number = category_of(categories, like)
        if c != lc:
            raise ValueError(f"kind {kind} and kind {like} aren't of one category")
        like_at = next(i for i in range(ranges[c], ranges[c + 1]) if entries[i][3] == like_number)
        if any(entries[i][3] == number for i in range(ranges[c], ranges[c + 1])):
            raise ValueError(f"kind {kind} has a message entry already")
        if count >= ranges[CATEGORY_COUNT - 1]:
            raise ValueError("itmsg.dat has no free entry left")
        at = ranges[c + 1]
        entries.insert(at, entries[like_at][:3] + bytes([number]))
        names.insert(at, names[like_at])
        texts.insert(at, texts[like_at])
        del entries[MESSAGE_SLOTS], names[MESSAGE_SLOTS], texts[MESSAGE_SLOTS]      # the unused last slots
        for k in range(c + 1, CATEGORY_COUNT - 1):
            ranges[k] += 1                   # (the last value is the last range's end, the slots' end: kept)
        for k in placed:
            if placed[k] >= at:
                placed[k] += 1
        placed[kind] = at
        count += 1
    data[3] = count
    data[ENTRIES_AT:ENTRIES_AT + 4 * MESSAGE_SLOTS] = b"".join(entries)
    data[RECORDS_AT:] = b"".join(names) + b"".join(texts)
    return bytes(data), bytes(ranges), placed


# itmsg.dat's second table: after the game's own (its 128 entries are full: 116 the game's, the rest RE4's), a 0x40 byte head
# ("RE4M") and a table of the same form, its own range bytes in the head (from +8); src/guest_weapons.cpp's message readers
# look an item kind up in it, the game's loader (0x6AB5F0: the next file goes after the whole file) loading it with the first
SECOND_MAGIC, SECOND_HEAD = b"RE4M", 0x40


def second_table(first, first_ranges, new, categories):
    """(the second table's bytes, its range bytes, {kind: its entry}): `new` [(kind, like kind)] each given an entry (a copy of
    the like kind's in the first table, found in its category's range of `first_ranges`, with the kind's number), name and
    description records (the like kind's, to be written over), in its category's range"""
    entries = [bytes(first[ENTRIES_AT + 4 * i:ENTRIES_AT + 4 * i + 4]) for i in range(MESSAGE_SLOTS)]
    data = bytearray(RECORDS_AT + RECORD * 2 * MESSAGE_SLOTS)
    by_category = {}
    for kind, like in new:
        c, number = category_of(categories, kind)
        if category_of(categories, like)[0] != c:
            raise ValueError(f"kind {kind} and kind {like} aren't of one category")
        like_number = category_of(categories, like)[1]
        by_category.setdefault(c, []).append((kind, number, like_number))
    placed, at, ranges = {}, 0, []
    for c in range(CATEGORY_COUNT):
        ranges.append(at)
        for kind, number, like_number in by_category.get(c, []):
            like_at = next(i for i in range(first_ranges[c], first_ranges[c + 1]) if entries[i][3] == like_number)
            data[ENTRIES_AT + 4 * at:ENTRIES_AT + 4 * at + 4] = entries[like_at][:3] + bytes([number])
            for record in (like_at, like_at + MESSAGE_SLOTS):
                k = record - like_at + at
                data[RECORDS_AT + RECORD * k:RECORDS_AT + RECORD * (k + 1)] = \
                    first[RECORDS_AT + RECORD * record:RECORDS_AT + RECORD * (record + 1)]
            placed[kind] = at
            at += 1
    ranges.append(at)
    if at > MESSAGE_SLOTS:
        raise ValueError("the second table's 128 entries are full")
    data[3] = at
    return bytes(data), bytes(ranges), placed


def with_second(first, second, ranges):
    """itmsg.dat: the game's table, then the head (its magic, the range bytes from +8) and the second table"""
    head = bytearray(SECOND_HEAD)
    head[:4] = SECOND_MAGIC
    head[8:8 + len(ranges)] = ranges
    return bytes(first) + bytes(head) + bytes(second)


# item0NN.dat: the class section from 0x18 is [3, class count, combination count, 10, then the offsets (from 0x18) of the
# class rows (0x18 bytes each), the per-class floats (4 bytes each), ten words and the combinations (3 halfwords each)], and
# the file's head is (offset, size) of its three sections (the classes, the items, the third)
SECTION, ROW = 0x18, 0x18


def with_class(game, item_dat, like_kind, kind, capacity=None, number=None, combos=None, weapon=True, fields=None):
    """(item0NN.dat bytes, the new class's number): a class for `kind`, a copy of the like kind's class (a weapon's when
    `weapon`) with this kind, and the magazine and weapon number when given, appended to the classes (its per-class float a
    copy of the like one's). `combos` [(the other kind, the result, the action)]: the class's own combinations, appended to
    the combinations (a class's +4 is the halfword index of its first, +6 how many: 0x5838F0 reads them from 0x7177A0, where
    the loader puts the file's; the Handgun's (0xC8 magazine, 0, 0xC) and (0xFA rounds, 0, 1 reload), the grenade
    launcher's (0x105 its rounds, its kind, 0x16 load) and its rounds' (the launcher, the launcher, 0x17), (their kind, their
    kind, 3 put together)); none: the like class's. The sections after it moved on by the row, the float, the combinations and
    padding to keep every section in its 16 byte place"""
    d = bytearray(item_dat)
    head = list(struct.unpack_from("<6I", d, 0))
    _, rows, count, words, at_rows, at_floats, at_words, at_combos = struct.unpack_from("<8I", d, SECTION)
    like = next((r for r in range(rows) if (not weapon or struct.unpack_from("<I", d, SECTION + at_rows + ROW * r)[0] & 1) and
                 struct.unpack_from("<H", d, SECTION + at_rows + ROW * r + 0x12)[0] == like_kind), None)
    if like is None:
        raise ValueError(f"no {'weapon ' if weapon else ''}class of kind {like_kind}")
    if any(struct.unpack_from("<H", d, SECTION + at_rows + ROW * r + 0x12)[0] == kind for r in range(rows)):
        raise ValueError(f"a class of kind {kind} is there already")
    if rows + 1 > 129:
        raise ValueError("the game's class table holds 129 classes")
    row = bytearray(d[SECTION + at_rows + ROW * like:SECTION + at_rows + ROW * (like + 1)])
    struct.pack_into("<H", row, 0x12, kind)
    if capacity is not None:
        struct.pack_into("<H", row, 8, capacity)
    if number is not None:
        row[0xE] = row[0xF] = number
    for at, value in (fields or {}).items():
        row[at] = value          # (bytes of the row set as another class's: the way it's held and fired)
    added = b""
    if combos is not None:
        struct.pack_into("<hh", row, 4, count, len(combos))
        added = b"".join(struct.pack("<3h", *c) for c in combos)
        if count + 3 * len(combos) > game.combos_room:
            raise ValueError(f"the game's combinations table holds {game.combos_room} halfwords")
    value = d[SECTION + at_floats + 4 * like:SECTION + at_floats + 4 * like + 4]
    end = SECTION + head[1]
    combos_end = SECTION + at_combos + 2 * count
    if head[0] != SECTION or head[2] != end or combos_end > end:
        raise ValueError("item0NN.dat's sections aren't where its head says")
    grow = ROW + 4 + len(added)
    padding = (-grow) % 16
    d[end:end] = bytes(padding)                                               # padding at the section's end
    d[combos_end:combos_end] = added                                          # the combinations after the last
    d[SECTION + at_words:SECTION + at_words] = value                          # the float after the last one
    d[SECTION + at_floats:SECTION + at_floats] = row                          # the row after the last one
    struct.pack_into("<3I", d, SECTION + 4, rows + 1, count + 3 * len(combos or ()), words)
    struct.pack_into("<3I", d, SECTION + 20, at_floats + ROW, at_words + ROW + 4, at_combos + ROW + 4)
    grow += padding
    head[1] += grow
    head[2] += grow
    head[4] += grow
    struct.pack_into("<6I", d, 0, *head)
    return bytes(d), rows


def with_combos(game, item_dat, more):
    """item0NN.dat bytes with the classes of each kind of `more` {kind: [(the other kind, the result, the action)]} given those
    combinations too: the combinations laid again, each class's after another's (a class's +4 its first's halfword index, +6
    how many), the ones no class names (the last: (0, 0, 0)) kept at the end; the sections after them moved on (16 byte places
    kept)"""
    d = bytearray(item_dat)
    head = list(struct.unpack_from("<6I", d, 0))
    _, rows, count, words, at_rows, at_floats, at_words, at_combos = struct.unpack_from("<8I", d, SECTION)
    old = list(struct.unpack_from(f"<{count}h", d, SECTION + at_combos))
    laid, used = [], set()
    for r in range(rows):
        row = SECTION + at_rows + ROW * r
        st, n = struct.unpack_from("<hh", d, row + 4)
        kind = struct.unpack_from("<H", d, row + 0x12)[0]
        extra = [h for c in more.get(kind, []) for h in c]
        if n <= 0 and not extra:
            continue
        mine = (old[st:st + 3 * n] if n > 0 else []) + extra
        used.update(range(st, st + 3 * max(n, 0)))
        struct.pack_into("<hh", d, row + 4, len(laid), len(mine) // 3)
        laid += mine
    laid += [old[i] for i in range(count) if i not in used]
    if len(laid) > game.combos_room:
        raise ValueError(f"the game's combinations table holds {game.combos_room} halfwords, not {len(laid)}")
    end = SECTION + head[1]
    start = SECTION + at_combos
    new_block = struct.pack(f"<{len(laid)}h", *laid)
    padding = (-(start + len(new_block) - SECTION)) % 16
    d[start:end] = new_block + bytes(padding)
    delta = (start + len(new_block) + padding) - end
    struct.pack_into("<I", d, SECTION + 8, len(laid))
    head[1] += delta
    head[2] += delta
    head[4] += delta
    struct.pack_into("<6I", d, 0, *head)
    return bytes(d)


def clone_object(objs, like_kind, kind):
    """OBJSnn.NBD bytes with the object of `like_kind` copied as an object of `kind`: its mesh appended, its bones (the root,
    id at +68, and the ones after it up to the next root) appended renumbered, the mesh's bones (its type 16 array) with them"""
    model = bh_model.Model(objs)
    body = model.bodies[model.i_ahi]
    records = model._bones()
    roots = [i for i, at in enumerate(records) if struct.unpack_from("<i", body, at + 4)[0] == -1]
    ids = [struct.unpack_from("<i", body, records[i] + 68)[0] for i in roots]
    if kind in ids:
        raise ValueError(f"the model has an object of kind {kind} already")
    which = ids.index(like_kind)
    first = roots[which]
    last = roots[which + 1] if which + 1 < len(roots) else len(records)
    shift = len(records) - first
    for b in range(first, last):
        node = bytearray(body[records[b] - 12:records[b] + 256])
        for field in (0, 4, 8, 12):          # its number, its parent, its first child, its next sibling
            v = struct.unpack_from("<i", node, 12 + field)[0]
            if v != -1:
                struct.pack_into("<i", node, 12 + field, v + shift)
        struct.pack_into("<i", node, 12 + 68, kind)
        body += node
    struct.pack_into("<I", body, 4, struct.unpack_from("<I", body, 4)[0] + (last - first))
    _list_object(body, len(records))
    struct.pack_into("<I", body, 8, len(body))
    meshes = model.meshes()
    mesh = bytearray(meshes[which])
    at = 12
    while at + 12 <= len(mesh):
        flags, count, size = struct.unpack_from("<III", mesh, at)
        if (flags >> 16) & 0xFF == 16:
            for k in range(count):
                struct.pack_into("<I", mesh, at + 12 + 4 * k, struct.unpack_from("<I", mesh, at + 12 + 4 * k)[0] + shift)
        at += size
    meshes.append(mesh)
    model.kids[model._kid(2)] = bh_model._list(bh_model._u32(model.kids[model._kid(2)], 0), meshes)
    return model.to_bytes()


def _list_object(body, root):
    """the AHI's first node (flags 0x80000000: the objects' root bone numbers, a word each) given one more object, the root
    bone `root`: the game builds its model id list (0x3ACBF0 the count, 0x3ACBF4 the ids, at 0x1D6230) from this list's count
    (0x1A2090) and entries (0x1A20C0), so an object missing from it is never drawn"""
    flags, count, size = struct.unpack_from("<III", body, 12)
    if flags not in (0x80000000, 0) or size != 12 + 4 * count:     # (File 2's flags are 0)
        raise ValueError(f"the AHI's first node isn't the objects' list ({flags:#x}, {count}, {size})")
    body[12 + size:12 + size] = struct.pack("<i", root)
    struct.pack_into("<II", body, 16, count + 1, size + 4)


class _Patched:
    """a member node whose read() gives its bytes with patches laid over them"""

    def __init__(self, node, patches):
        data = bytearray(node.read())
        for offset, chunk, variant in patches:
            if variant == 0 and node.offset <= offset < node.offset + node.size:
                data[offset - node.offset:offset - node.offset + len(chunk)] = chunk
        self.data, self.offset, self.size = bytes(data), node.offset, node.size

    def read(self):
        return self.data


def placed_items(game, scenario, kinds, patches, offset=(50.0, 0.0, 0.0), new=(), edits=None):
    """{member: bytes} of the scenario's item files (as `patches`, [(disc offset, bytes, variant)], leave them) with, for each
    (like kind, kind, quantity) of `kinds`, one item of the kind laid beside the first placed item of the like kind (in its
    room, its place moved by `offset`), in every variant's table; a kind whose like kind isn't placed in the scenario gets
    none. `new` and `edits` are more items and changes to the scenario's own, as bh_items.grown takes them (the Studio's)"""
    items = bh_items.Items(game, scenario)
    items.dat = _Patched(items.dat, patches)
    items.tbls = {name: _Patched(node, patches) for name, node in items.tbls.items()}
    new, beside = list(new), {}
    for like_kind, kind, quantity in kinds:
        like = next((item for item in items.items if like_kind in {k for k, _ in item.kinds.values()}), None)
        if like is not None:
            k = beside[like.number] = beside.get(like.number, 0) + 1     # the second beside one item further on
            x, y, z = like.position
            new.append({"room": like.room, "position": [x + k * offset[0], y + k * offset[1], z + k * offset[2]],
                        "kind": kind, "quantity": quantity, "like": like.number})
    return bh_items.grown(items, new, edits)
