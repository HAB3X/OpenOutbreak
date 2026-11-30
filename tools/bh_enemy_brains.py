#!/usr/bin/env python3
"""Any brain on any body (File 1): the Studio's enemies each choose a body (their own zombie model, or one of Resident Evil 4's)
and a brain (Outbreak's zombie or RE4's Ganado; on Outbreak's brain, whether it dies as RE4's Ganados do). The runtime
(src/re4_enemies.h) tells them apart by class: a zombie's class byte picks its model (E01_nn.NBD) and the RE4 pack's
em10/brains.txt gives a class its brain. So the build gives each different choice a class of its own:

- a class with a model slot of its own that no placement of any File 1 scenario uses (free_classes), so a brain written for it
  reaches no zombie of the game's own, here or in another scenario (the pack folder is the player's, read by every run). A
  zombie's model comes from its class's entry in the submain overlay's class table (CLASS_TABLE): its first byte the model
  slot. Classes 7 to 60 mostly have slot class - 1, which loads E01_<class>.NBD (the bar's classes 9, 10, 11 and 13, slots
  8 to 12, read E01_09, 10, 11 and 13 from the disc: --log iop's reads), and unused ones share slot 2 (classes 2, 5, 6,
  53, 55, 61 on): a class there has no model of its own (class 2 given an RE4 body in E01_02 came in as a zombie);
- its model: the RE4 body built from the player's RE4 disc (tools/guest/re4_as_enemy.body_model, the class's own model the
  template), or a copy of the zombie's own model;
- the placements' class bytes pointed at it, and brains.txt and the pack's em10/ written to the pack folder.
The motion banks are a kind's, not a class's (every zombie of the bar, of classes 9 to 13 and 85, had the same banks at
record +0x514): a class of its own changes only the model.

An enemy's edit (the Studio's: tools/bh_room_patch.py's enemies and new_enemies) may carry
    "body": "own" | a body of re4_as_enemy.choices ("em10:0", "salvador"),
    "brain": "outbreak" | "ganado"   (default: Outbreak's for its own body, the Ganado's for an RE4 one),
    "deaths": "re4" | "outbreak"     (on Outbreak's brain; default RE4's, as the runtime has it)
and only kind 1 (the zombie) takes them.
"""
import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.append(str(Path(__file__).resolve().parent / "guest"))

# The submain overlay's (PROG/SUBMAIN.BIN, loaded at 0x340000) table of each kind's class table (8 bytes a kind: where, count);
# a class's entry is 16 bytes, its first byte the model slot (f_001b7950 reads entries by kind and class)
SUBMAIN, SUBMAIN_BASE, KIND_TABLES, CLASS_ENTRY = "/PROG/SUBMAIN.BIN", 0x340000, 0x357500, 16
ZOMBIE = 1
KEYS = ("body", "brain", "deaths", "re4_set", "re4_flag", "re4_item")


def free_classes(game):
    """The zombie classes a choice can take, in order: each with a model slot of its own that loads E01_<class>.NBD (slot
    class - 1) and no enemy placement of any of the game's scenarios"""
    import struct

    import bh_archive as archive
    import bh_enemies
    import bh_studio

    arc = archive.Archive(game)
    submain = arc.open(SUBMAIN).read()
    at, count = struct.unpack_from("<II", submain, KIND_TABLES + 8 * ZOMBIE - SUBMAIN_BASE)
    slots = [submain[at - SUBMAIN_BASE + CLASS_ENTRY * c] for c in range(count)]
    used = {e.kind for s in bh_studio.scenarios(game) for e in bh_enemies.Enemies(game, s).enemies if e.id == ZOMBIE}
    models = {n.upper() for n, _ in arc.open("/NETBIO00.DAT/romdata.afs").members()}
    return [c for c in range(count) if slots[c] == c - 1 and slots.count(slots[c]) == 1 and c not in used
            and f"E01_{c:02d}.NBD" in models]


def pack_folder():
    """The RE4 pack's folder: $BH_RE4_PACK, else the launcher's (src/re4_pack.cpp reads the same)"""
    folder = os.environ.get("BH_RE4_PACK")
    if folder:
        return Path(folder)
    return settings_root() / "Biohazard Outbreak Launcher" / "Packs" / "re4"


def settings_root():
    """The folder the games' settings folders are in: the runtime's ps2_settings_root (platform_mac.cpp, platform_win32.cpp,
    platform_linux.cpp)"""
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support"
    if sys.platform == "win32":
        return Path(os.environ["APPDATA"])
    data = os.environ.get("XDG_DATA_HOME", "")
    return Path(data) if data.startswith("/") else Path.home() / ".local" / "share"


def choice(change):
    """(body, brain, deaths, (set, flag, item, count)) of an enemy's edit, the defaults filled in; None when it chose nothing.
    The set and flag are RE4's placement's own for its brain (cEm::set, cEm::flag: em23's start on a corpse, em24's in a box and
    its box opened), 0 unless given; the item what it drops (re4_item [RE4's ITEM_ID, count]: cEm::setItem's, a box's), -1 none"""
    if not any(k in change for k in KEYS):
        return None
    body = change.get("body", "own")
    brain = change.get("brain", "outbreak" if body == "own" else "ganado")
    deaths = change.get("deaths", "re4") if brain == "outbreak" else "re4"
    if brain not in ("outbreak", "ganado") or deaths not in ("re4", "outbreak"):
        raise ValueError(f"an enemy's brain {brain!r} or deaths {deaths!r} isn't one there is")
    item, count = change.get("re4_item", (-1, 0))
    return body, brain, deaths, (int(change.get("re4_set", 0)), int(change.get("re4_flag", 0)), int(item), int(count))


def brains_line(cls, brain, deaths, weapon=None, module="em10", parasite=None, start=(0, 0, -1, 0), body_type=0):
    """The runtime's brains.txt line of a class (src/re4_enemy_packs.h): its brain (Outbreak's, em10's Ganado's, or another
    module's, by `module`, the brain's), how it dies, what its RE4 body holds, the module of the parasite it carries, its
    placement's set, flag and item (`start`), and its body's type (cModel::type: em2d's 4 the flyer) for a module's own brain"""
    import re4_as_enemy

    word = brain if brain == "outbreak" or module == "em10" else module
    return (f"{cls} {word}" + (" no-re4-deaths" if deaths == "outbreak" else "")
            + (f" weapon {re4_as_enemy.weapon_words(weapon)}" if weapon else "") + (f" parasite {parasite}" if parasite else "")
            + (f" set {start[0]}" if start[0] else "") + (f" flag {start[1]}" if start[1] else "")
            + (f" item {start[2]} {start[3]}" if len(start) > 2 and start[2] >= 0 else "")
            + (f" type {body_type}" if body_type and module != "em10" else "") + "\n")


def made(game, scenario, edits, re4_disc):
    """(the edits without the choices and with their enemies' classes moved, {(pack, member): bytes} of the models, report
    lines). `re4_disc` () -> the RE4 disc's path, raising ValueError when there is none. The pack folder's em10/ and brains.txt
    are written when anything was chosen"""
    import copy

    import bh_archive as archive
    import bh_enemies

    edits = copy.deepcopy(edits)
    chosen = []      # (the enemy's change, its kind, its class, its choice)
    disc_enemies = None
    ceilings = {}    # {room member: the Studio's ceiling height or None} of the rooms with an enemy that walks ceilings (em2d)
    studio_ceilings = {member: spec.pop("ceiling") for member, spec in edits.get("rooms", {}).items() if "ceiling" in spec}
    for member, spec in edits.get("rooms", {}).items():
        for change in list(spec.get("enemies", {}).values()) + spec.get("new_enemies", []):
            if str(change.get("body", "")).split(":")[0] == "em2d":
                ceilings[member] = studio_ceilings.get(member)
    for spec in edits.get("rooms", {}).values():
        for number, change in spec.get("enemies", {}).items():
            pick = choice(change)
            for k in KEYS:
                change.pop(k, None)
            if pick is None:
                continue
            if disc_enemies is None:
                disc_enemies = {e.number: e for e in bh_enemies.Enemies(game, scenario).enemies}
            enemy = disc_enemies[int(number)]
            chosen.append((change, change.get("id", enemy.id), change.get("class", enemy.kind), pick))
        for change in spec.get("new_enemies", []):
            pick = choice(change)
            for k in KEYS:
                change.pop(k, None)
            if pick is not None:
                chosen.append((change, change.get("id"), change.get("class"), pick))
    # the defaults on its own body are the runtime's own: nothing to make
    chosen = [c for c in chosen if c[3] != ("own", "outbreak", "re4", (0, 0, -1, 0))]
    if not chosen:
        return edits, {}, []
    if game != "file1":
        return edits, {}, ["RE4 bodies and brains: made for File 1 so far; this scenario's enemies keep their own"]
    others = [c for c in chosen if c[1] != ZOMBIE]
    if others:
        raise ValueError(f"{len(others)} enemies of other kinds than the zombie (1) were given a body or brain: only zombies take them")
    try:
        iso = re4_disc()
    except ValueError as error:
        return edits, {}, [f"RE4 bodies and brains: not made ({error}); {len(chosen)} enemies keep their own"]
    import re4_as_enemy
    import re4_costumes
    import re4_enemies

    combos = []
    for _, _, cls, (body, brain, deaths, start) in chosen:
        key = (body if body != "own" else f"own:{cls}", brain, deaths, start)
        if key not in combos:
            combos.append(key)
    free = free_classes(game)
    if len(combos) > len(free):
        raise ValueError(f"{len(combos)} different bodies and brains: there are {len(free)} free zombie classes ({free})")
    slot = dict(zip(combos, free))
    for change, _, cls, (body, brain, deaths, start) in chosen:
        change["class"] = slot[(body if body != "own" else f"own:{cls}", brain, deaths, start)]

    romdata = dict(archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members())
    packs = re4_enemies.Packs(iso)
    catalog = re4_as_enemy.catalogue()
    names = {c["key"]: c["name"] for c in re4_as_enemy.choices(catalog)}
    members, report, brains, modules = {}, [], "", {"em10"}
    for (body, brain, deaths, start), cls in slot.items():
        name = f"E01_{cls:02d}.NBD"
        if body.startswith("own:"):
            own = f"E01_{int(body[4:]):02d}.NBD"
            if own not in romdata:
                raise ValueError(f"class {body[4:]} has no model ({own}) to copy")
            members[("romdata.afs", name)] = romdata[own].read()
            what = f"its own model (class {body[4:]})"
        else:
            if body not in names:
                raise ValueError(f"{body}: not a body of the RE4 catalogue")
            data = re4_as_enemy.body_model(packs, catalog, body, romdata[name].read())
            members[("romdata.afs", name)] = data
            what = f"{names[body]} ({len(data):,} bytes, {name} was {romdata[name].size:,})"
        look = re4_costumes.LOOKS.get(body)
        module = "em10" if body.startswith("own:") else re4_as_enemy.brain_module(re4_as_enemy.body_module(body))
        if module != "em10" and brain == "outbreak":
            raise ValueError(f"{body}: Outbreak's brain runs RE4's Ganados' bodies only (its motions are mapped to em10's)")
        modules.add(module)
        parasite = look.get("parasite") if look and brain != "outbreak" else None
        if parasite:
            modules.add(parasite)
        body_type = int(body.split(":")[1]) if not look and not body.startswith("own:") and ":" in body else 0
        brains += brains_line(cls, brain, deaths, re4_costumes.WEAPONS[look["weapon"]] if look and look.get("weapon") else None,
                              module, parasite, start, body_type)
        whose = "Outbreak's" if brain == "outbreak" else "the " + re4_as_enemy.MODULE_NAMES.get(module, "Ganado" if module == "em10" else module)
        whose += "" if whose.endswith("'s") else "'" if whose.endswith("s") else "'s"
        report.append(f"RE4 bodies and brains: class {cls}: {what}, {whose} brain"
                      + (", dies as Outbreak's zombies do" if deaths == "outbreak" else ""))
    folder = pack_folder()
    motions = sum(re4_as_enemy.pack_written(packs, folder, module=m) for m in sorted(modules))
    (folder / "brains.txt").write_text(brains)
    if ceilings:
        import re4_ceilings

        for member, height in sorted(ceilings.items()):
            room = member.lower().replace(".rdt", "")
            count = re4_ceilings.write(folder, game, scenario, room, height)
            report.append(f"RE4 bodies and brains: {room}'s ceilings for the Novistadors: {count} triangles from its model"
                          + (f", the Studio's height {height} elsewhere" if height is not None else ""))
    (folder / "em10" / "brains.txt").unlink(missing_ok=True)    # (where builds before the modules wrote it: the runtime's fallback)
    report.append(f"RE4 bodies and brains: {len(chosen)} enemies in {len(slot)} classes; the packs ({', '.join(sorted(modules))}: "
                  f"{motions} motions) and brains.txt written to {folder}")
    return edits, members, report


def bodies(packs):
    """[{"key", "name"}] of the RE4 bodies there are (re4_as_enemy.choices), each once: RE4's areas' packs repeat types (em12's
    type 0 is em10's, model for model), so a body whose models and textures are byte for byte an earlier one's is left out"""
    import hashlib

    import re4_as_enemy
    import re4_costumes

    catalog = re4_as_enemy.catalogue()
    seen, out = set(), []
    for c in re4_as_enemy.choices(catalog):
        look = re4_costumes.LOOKS.get(c["key"])
        module, number = look["type"] if look else c["key"].split(":")
        roles = look["roles"] if look else None
        models = [m for m in catalog[module]["types"][number] if (m["role"] in roles if roles else not m["optional"])]
        entries = packs.entries(f"{module}.dat")
        digest = hashlib.sha1(b"".join(entries[m["entry"]] + entries[m["texture"]] for m in models)
                              + (look.get("weapon", "") + look.get("parasite", "") if look else "").encode()).digest()
        if digest not in seen:
            seen.add(digest)
            out.append(c)
    return out


def picture(packs, key, path):
    """A PNG of the body `key` from the front, written to `path`"""
    import preview
    import re4_as_enemy

    parts, _ = re4_as_enemy.body_parts(packs, re4_as_enemy.catalogue(), key)
    meshes = []
    for positions, _, uvs, strips, image, _, _ in parts:
        triangles = [(s[i], s[i + 1], s[i + 2]) for s in strips for i in range(len(s) - 2)]
        meshes.append((positions, uvs, triangles, image))
    preview.render(meshes, str(path), size=256, yaw_list=(0,))


def main(argv):
    """bh_enemy_brains.py BODIES.json: the bodies there are (re4_as_enemy.choices), for a look"""
    import re4_as_enemy

    print(json.dumps(re4_as_enemy.choices(re4_as_enemy.catalogue()), indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
