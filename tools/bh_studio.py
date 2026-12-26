#!/usr/bin/env python3
"""Outbreak Studio: the level editor for File 1 and File 2. A local web page (tools/studio/web) over these tools' readers and patch builders.

    bh_studio.py [GAME [SCENARIO]] [--port N] [--no-open]

GAME is file1 or file2 (File 2 by default), SCENARIO the scenario's number (40 is File 2's first). Your work is kept in work/studio/ and the page saves it as you go;
Build writes work/studio/GAME-play.patch (the English patch, if the game has one, and your edits, through tools/bh_studio_build.py) and Play starts the game with it.
docs/studio/PLAN.md says what the editor is for and what it can do so far.
"""
import io
import json
import os
import re
import struct
import subprocess
import sys
import threading
import time
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

import bh_archive as archive
import bh_rdt as rdt
import bh_rdt_edit as legacy
import bh_rdt_map as maps
import bh_autoplay
import bh_studio_build as studio_build

ROOT = Path(__file__).resolve().parent.parent
WEB = Path(__file__).resolve().parent / "studio" / "web"
GUEST = Path(__file__).resolve().parent / "guest"     # the other games' readers (tools/guest), for their objects
sys.path.append(str(GUEST))      # after this folder's own modules, so none of theirs is taken for one of these
WIKI = Path.home() / "Documents" / "outbreak-research" / "Documentation" / "docs" / "game data" / "rooms.md"
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8", ".svg": "image/svg+xml",
         ".png": "image/png", ".json": "application/json", ".woff2": "font/woff2"}


def scenarios(game):
    return sorted({int(pack[1:4]) for pack, _, _ in rdt.rooms(game)})


class Studio:
    def __init__(self, game, scenario):
        self.lock = threading.Lock()
        self.game, self.scenario = game, scenario
        self.names = maps.room_names(str(WIKI)) if WIKI.exists() else {}
        self.cache = {}
        self.process = None

    # ---- what the page asks for
    def scene(self):
        with self.lock:
            key = ("scene", self.game, self.scenario)
            if key not in self.cache:
                rooms = maps.build(self.game, self.scenario, self.names, False)
                self.cache[key] = {"game": self.game, "scenario": self.scenario, "rooms": rooms, "scenarios": scenarios(self.game),
                                   "ops": {str(k): list(v) for k, v in rdt.OPS.items()}, "start_room": start_room(self.game, self.scenario)}
            return self.cache[key]

    def model(self, file, game=None, scenario=None):
        """A room's model as JSON (bh_rdt_edit.model_json), of this scenario or (for the Library) of any scenario of either game: then its pictures are
        named "game:scenario:number", which the page asks /api/tex for with that scenario"""
        game, scenario = game or self.game, int(scenario or self.scenario)
        with self.lock:
            key = ("model", game, scenario, file)
            if key not in self.cache:
                model = legacy.model_json(game, scenario, file)
                if (game, scenario) != (self.game, self.scenario) and "tids" in model:
                    model = {**model, "tids": [f"{game}:{scenario}:{n}" for n in model["tids"]]}
                self.cache[key] = model
            return self.cache[key]

    def texture(self, index, game=None, scenario=None):
        game, scenario = game or self.game, int(scenario or self.scenario)
        with self.lock:
            key = ("tex", game, scenario, index)
            if key not in self.cache:
                self.cache[key] = legacy.texture_png(game, scenario, index)
            return self.cache[key]

    def levels(self):
        """Every scenario of both games (the Library brings objects from any of them): [{"game", "scenario", "rooms": [room file of each room's first variant]}]"""
        with self.lock:
            if ("levels",) not in self.cache:
                out = []
                for game in ("file1", "file2"):
                    try:
                        rooms = rdt.rooms(game)
                    except (FileNotFoundError, KeyError):
                        continue           # (that game's disc isn't set up here)
                    for scenario in sorted({int(pack[1:4]) for pack, _, _ in rooms}):
                        files = sorted(m for pack, m, _ in rooms if int(pack[1:4]) == scenario and m.lower().endswith("00.rdt"))
                        out.append({"game": game, "scenario": scenario, "rooms": files})
                self.cache[("levels",)] = out
            return self.cache[("levels",)]

    def character(self, kind, cls):
        """The model an enemy of `kind` and class `cls` is drawn with ({"file", "model"}), or {"file": None, "reason"} when it has none (bh_characters)"""
        import bh_characters

        with self.lock:
            key = ("character", self.game, kind, cls)
            if key not in self.cache:
                file = bh_characters.model_file(self.game, kind, cls)
                self.cache[key] = ({"file": file, "model": bh_characters.character_json(self.game, file)} if file else
                                   {"file": None, "reason": f"no E{kind:02d}_{cls:02d}.NBD on the disc for this kind and class"})
            return self.cache[key]

    def character_picture(self, key):
        import bh_characters

        with self.lock:
            cache_key = ("character picture", self.game, key)
            if cache_key not in self.cache:
                self.cache[cache_key] = bh_characters.picture_png(self.game, key)
            return self.cache[cache_key]

    # ---- Resident Evil 4's room objects (tools/guest/re4_objects.json), for the Library
    def re4_objects(self):
        """The catalogue's objects ({"name", "label", "size": centimetres, "textures"}), or {"error"} when no RE4 disc is named"""
        items = json.loads((GUEST / "re4_objects.json").read_text())
        try:
            re4_disc()
        except ValueError as error:
            return {"error": str(error), "objects": []}
        return {"objects": [{"name": i["name"], "label": i["label"], "size": [round(v / 10) for v in i["size_mm"]], "triangles": i["triangles"],
                             **({"kind": i["behaviour"]["kind"]} if "behaviour" in i else {}), **_re4_lift(i)} for i in items]}

    def re4_model(self, name):
        """An RE4 object as the 3D view takes a model (model_json's form): one mesh on one bone, a group of triangles per texture, whose pictures are named
        "re4:NAME:K" (re4_texture)"""
        import base64

        with self.lock:
            key = ("re4 model", name)
            if key not in self.cache:
                g = re4_geometry(name)
                pack = lambda kind, values: base64.b64encode(struct.pack(f"<{len(values)}{kind}", *values)).decode()
                groups = {}
                for t, k in zip(g["triangles"], g["triangle_textures"]):
                    groups.setdefault(k, []).extend(t)
                colour = [0.45, 0.45, 0.45, 1.0]       # as the page draws a model of your own (gl.js geometryMesh)
                mesh = {"mesh": 0, "bone": 0, "additive": False, "c": pack("f", colour * len(g["positions"])),
                        "p": pack("f", [c for p in g["positions"] for c in p]), "uv": pack("f", [c for uv in g["uvs"] for c in uv]),
                        "groups": [{"m": k, "i": pack("I", ids)} for k, ids in sorted(groups.items())]}
                self.cache[key] = {"bones": [[-1, [1, 1, 1], [0, 0, 0], [0, 0, 0]]], "meshes": [mesh],
                                   "tids": [f"re4:{name}:{k}" for k in range(len(g["textures"]))], "objects": 1}
            return self.cache[key]

    def re4_texture(self, name, k):
        import io

        with self.lock:
            key = ("re4 tex", name, k)
            if key not in self.cache:
                out = io.BytesIO()
                re4_geometry(name)["textures"][k].save(out, "PNG")
                self.cache[key] = out.getvalue()
            return self.cache[key]

    # ---- Resident Evil 4's weapons (tools/guest/re4_weapons_outbreak.py), for the Library's Weapons
    def re4_weapons(self):
        """{"weapons": [{"item", "name", "kind", "quantity"}]} an item of this scenario can be, or {"error"} (no RE4 disc named,
        or a game the weapons aren't made for yet)"""
        import re4_weapons_outbreak

        try:
            re4_disc()
        except ValueError as error:
            return {"error": str(error), "weapons": []}
        with self.lock:
            key = ("re4 weapons", self.game, self.scenario)
            if key not in self.cache:
                self.cache[key] = re4_weapons_outbreak.placeable(self.game, self.scenario)
            weapons = self.cache[key]
        if weapons is None:
            return {"error": "Resident Evil 4's weapons are made for File 1 so far", "weapons": []}
        return {"weapons": weapons}

    def re4_weapon_picture(self, item):
        """a PNG of RE4 weapon or ammunition `item` (its RE4 item number, "0x27"), drawn from the RE4 disc once and kept in
        work/studio"""
        import re4_weapons_outbreak

        path = ROOT / "work" / "studio" / "re4_weapons" / f"{item}.png"
        with self.lock:
            if not path.exists():
                path.parent.mkdir(parents=True, exist_ok=True)
                re4_weapons_outbreak.picture(re4_disc(), item, path)
        return path.read_bytes()

    # ---- Resident Evil 4's enemies' bodies (tools/bh_enemy_brains.py), for the Library's Enemies and the inspector's Body
    def re4_enemies(self):
        """{"bodies": [{"key", "name"}]} the RE4 bodies an enemy can have, or {"error"} (no RE4 disc named, or not File 1)"""
        import bh_enemy_brains
        import re4_enemies

        if self.game != "file1":
            return {"error": "RE4's bodies and brains are made for File 1 so far", "bodies": []}
        try:
            iso = re4_disc()
        except ValueError as error:
            return {"error": str(error), "bodies": []}
        with self.lock:
            if ("re4 bodies",) not in self.cache:
                self.cache[("re4 bodies",)] = bh_enemy_brains.bodies(re4_enemies.Packs(iso))
            return {"bodies": self.cache[("re4 bodies",)]}

    def re4_enemy_picture(self, key):
        """a PNG of RE4 body `key` ("em10:0", "salvador"), drawn from the RE4 disc once and kept in work/studio"""
        import bh_enemy_brains
        import re4_enemies

        if key not in {b["key"] for b in self.re4_enemies()["bodies"]}:
            raise ValueError(f"{key}: not an RE4 body")
        path = ROOT / "work" / "studio" / "re4_enemies" / f"{key.replace(':', '_')}.png"
        with self.lock:
            if not path.exists():
                path.parent.mkdir(parents=True, exist_ok=True)
                bh_enemy_brains.picture(re4_enemies.Packs(re4_disc()), key, path)
        return path.read_bytes()

    def messages(self):
        with self.lock:
            key = ("msg", self.game, self.scenario)
            if key not in self.cache:
                self.cache[key] = legacy.messages_json(self.game, self.scenario)
            return self.cache[key]

    # ---- the project: the edits, as tools/bh_room_patch.py reads them
    def project_path(self):
        return ROOT / "work" / "studio" / f"{self.game}-r{self.scenario:03d}.json"

    def project(self):
        path = self.project_path()
        return json.loads(path.read_text()) if path.exists() else {"edits": {"rooms": {}, "models": {}}, "meta": {}}

    def save_project(self, body):
        path = self.project_path()
        path.parent.mkdir(parents=True, exist_ok=True)
        tmp = path.with_suffix(".tmp")
        tmp.write_text(json.dumps(body, indent=1))
        tmp.replace(path)

    def switch(self, game, scenario):
        # the game names the project file (project_path), so only the two games' names are taken
        if game not in ("file1", "file2") or scenario not in scenarios(game):
            raise ValueError(f"no scenario {scenario} of {game}")
        with self.lock:
            self.game, self.scenario = game, scenario

    # ---- build and play
    def english_patch(self):
        path = ROOT / "build" / f"english-{self.game}.patch"
        if not path.exists():
            subprocess.run([sys.executable, str(ROOT / "tools" / "bh_build_patch.py"), self.game, str(path)], check=False)
        return path if path.exists() else None

    def build(self, edits, english=True, name=None):
        out = ROOT / "work" / "studio" / (name or f"{self.game}-play.patch")
        out.parent.mkdir(parents=True, exist_ok=True)
        base = [str(self.english_patch())] if english and self.english_patch() else []
        started = time.time()
        import bh_enemy_brains
        edits = re4_boxes_as_enemies(self.game, self.scenario, edits)
        edits, enemy_members, enemy_report = bh_enemy_brains.made(self.game, self.scenario, edits, re4_disc)
        edits, weapon_items = re4_weapon_items(edits)
        weapon_members, weapon_report = {}, []
        # (RE4's enemies and crates drop RE4's healing items and ammunition: their kinds made even with no RE4 item placed)
        drops = bool(enemy_members)
        if weapon_items is not None or drops:
            base, weapon_members, weapon_report = re4_weapons_made(self.game, self.scenario, weapon_items or {"edits": {}, "new": []},
                                                                   base, out, drops)
        models, pictures = grown_models(self.game, self.scenario, edits)
        models.update(re4_player_motions(self.game, edits, bool(enemy_members)))
        edits = re4_object_areas(self.game, self.scenario, edits)
        sound_report = re4_sounds_written(edits)
        (leon_members, leon_motions), leon_report = re4_leon_members(self.game)
        effects_report = re4_effects_written(bool(enemy_members) or weapon_items is not None) + leon_report
        report = studio_build.compose(self.game, scenery_as_models(self.game, self.scenario, edits), str(out), base,
                                      members={**leon_members, **with_leon_motions({**enemy_members, **weapon_members, **models}, leon_motions),
                                               **repainted(self.game, self.scenario, edits),
                                               **moved_start(self.game, self.scenario, edits)},
                                      pictures={f"r{self.scenario:03d}.afs": pictures} if pictures else None)
        report = enemy_report + weapon_report + sound_report + effects_report + report
        return {"patch": str(out), "report": report, "seconds": round(time.time() - started, 2), "bytes": out.stat().st_size}

    def play(self, patch, hops=None, at=None):
        self.stop()
        self.status = ""
        disc = archive.disc_path(self.game)
        if hops is not None and bh_autoplay.supported(self.game, self.scenario):
            self.process = bh_autoplay.start(self.game, self.scenario, patch, [tuple(h) for h in hops], tuple(at) if at else None, self.set_status).process
            return {"pid": self.process.pid, "automated": True}
        command = [str(ROOT / "build" / f"biohazard-{self.game}"), "--disc", disc]
        if patch:
            command += ["--patch", patch]
        self.process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        return {"pid": self.process.pid, "automated": False}

    def set_status(self, text):
        self.status = text

    def stop(self):
        if self.process and self.process.poll() is None:
            self.process.terminate()
        self.process = None


def re4_weapon_items(edits):
    """(the edits, the scenario's items for the weapons' build): when an item of the edits is an RE4 weapon (an item with
    "re4", the weapon's number, as the Library's Weapons put one), every item change of the scenario is taken out of the
    rooms' edits and given as {"edits", "new"} (bh_items' forms, a new item's room from its room's name) to
    re4_weapons_outbreak.made, which makes them in the item files it grows with the new kinds' classes (two builds of one
    item file can't both be laid); else (the edits, None)"""
    import copy
    import re

    rooms = edits.get("rooms", {})
    if not any(item.get("re4") for spec in rooms.values() for item in [*spec.get("new_items", []), *spec.get("items", {}).values()]):
        return edits, None
    edits = copy.deepcopy(edits)
    out = {"edits": {}, "new": []}
    for member, spec in list(edits["rooms"].items()):
        out["edits"].update({number: {k: v for k, v in change.items() if k != "re4"} for number, change in spec.pop("items", {}).items()})
        room = int(re.fullmatch(r"r\d{3}(\d\d)\d\d\.rdt", member.lower()).group(1))
        out["new"] += [{**{k: v for k, v in item.items() if k != "re4"}, "room": item.get("room", room)} for item in spec.pop("new_items", [])]
        if not spec:
            del edits["rooms"][member]
    return edits, out


def re4_weapons_made(game, scenario, items, base, out, drops=False):
    """(the base patches with the weapons' own ranges after them, the weapons' members, report lines): RE4's weapons made over
    `base` (tools/guest/re4_weapons_outbreak.made), the scenario's `items` in their item files; `drops`: the scenario has RE4
    drop sources; the ranges are written beside OUT (OUT.weapons)"""
    import bh_patchfile
    import re4_weapons_outbreak

    if game != "file1":
        raise ValueError("Resident Evil 4's weapons are made for File 1 so far")
    ranges, members, report = re4_weapons_outbreak.made(re4_disc(), base, items={scenario: items}, beside=False,
                                                        drops={scenario} if drops else ())
    own = Path(str(out) + ".weapons")
    bh_patchfile.write_patch(str(own), ranges)
    return base + [str(own)], members, report


def start_records(game, scenario):
    """(the scenario's event file bytes, [word index of the room in each opening `SetCharacterStart slot, room, slot` record]): the first run of op 0x69 records, one a character
    (measured, file 2 zoo: the rooms in them are where each of the four starts; the start spot is that room's own). ([], None) when the scenario has none"""
    import struct

    disc = archive.Archive(game)
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            data = disc.open(f"{dat}/r{scenario:03d}.afs/r{scenario:03d}.evb").read()
            break
        except FileNotFoundError:
            continue
    else:
        return None, []
    words = struct.unpack(f"<{len(data) // 4}I", data)
    found, i = [], 0
    while i + 3 < min(len(words), 400):
        if words[i] == 0x2000069 and words[i + 1] == len(found):       # one for each slot in turn: 0, 1, 2, 3
            found.append(i + 2)
            i += 4
        elif found:
            break
        else:
            i += 1
    return data, found


def start_room(game, scenario):
    data, at = start_records(game, scenario)
    if not at:
        return None
    import struct

    return struct.unpack_from("<I", data, 4 * at[0])[0]


def moved_start(game, scenario, edits):
    """{(pack, member): bytes}: the scenario's event file with its characters starting in the room edits["start_room"] names"""
    import struct

    if edits.get("start_room") is None:
        return {}
    data, at = start_records(game, scenario)
    if not at:
        raise ValueError("this scenario's start room isn't known")
    out = bytearray(data)
    for w in at:
        struct.pack_into("<I", out, 4 * w, int(edits["start_room"]))
    return {(f"r{scenario:03d}.afs", f"r{scenario:03d}.evb"): bytes(out)}


def _room_model(disc, scenario, name):
    """The bytes of a room model (`name`, an .nbd) of the scenario's pack, from whichever of the disc's two archives holds it"""
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            return disc.open(f"{dat}/r{scenario:03d}.afs/{name}").read()
        except FileNotFoundError:
            continue
    raise ValueError(f"{name}: not on the disc")


def scenery_as_models(game, scenario, edits):
    """The page keeps a room's moved objects under the room (`scenery`: object number -> scale, rotation, offset); the patch builder reads them as the room model's bones
    (each object's own, bh_nbd.mesh_bones). Rooms that also made copies of objects (`new_objects`) are left out: their models are rebuilt whole (grown_models)"""
    import bh_nbd

    models = {name: dict(spec) for name, spec in edits.get("models", {}).items()}
    disc = archive.Archive(game)
    for file, spec in edits.get("rooms", {}).items():
        if spec.get("new_objects") or not spec.get("scenery"):
            continue
        name = file.replace(".rdt", ".nbd")
        data = _room_model(disc, scenario, name)
        ahi = next(c for c in bh_nbd.chunks(data) if c[0] == "AHI")
        carriers = bh_nbd.mesh_bones(data, ahi[1], ahi[2])
        bones = models.setdefault(name, {}).setdefault("bones", {})
        for number, change in spec["scenery"].items():
            bones[str(carriers[int(number)])] = change
    return {**edits, "models": models}


# The largest room model (.nbd) known to load. File 1: measured in the bar (r0010100, 1,266,944 bytes as on the disc) grown with Resident Evil 4 objects:
# 1,517,824 bytes drew and played; 1,600,512, 1,683,200 and 1,848,704 crashed as the room loaded and 1,766,016 left the room undrawn. File 2: not
# measured, so its own largest (r0150302.nbd)
ROOM_MODEL_MOST = {"file1": 1_517_824, "file2": 1_856_448}


def grown_models(game, scenario, edits):
    """({(pack, member): bytes} of the room models that got copies of objects: each copy appended (bh_nbd.clone_object), then every object's changes
    written in; [the .sld bytes of the pictures brought from other scenarios, in the order they take the numbers after the scenario's own]).
    A Library object of another scenario or game (`library` with "game" and "scenario") brings its pictures: each is laid as a new picture after the
    scenario's last (bh_studio_build.compose: the pack's member and the _h.bin's count) and the object's materials name it"""
    import bh_model
    import bh_nbd

    out, new_pictures, brought = {}, [], {}
    disc = archive.Archive(game)
    own_count = None
    for file, spec in edits.get("rooms", {}).items():
        if not spec.get("new_objects"):
            continue
        name = file.replace(".rdt", ".nbd")
        data = _room_model(disc, scenario, name)
        sources = {}
        handles = _lever_handles(len(bh_model.Model(data).meshes()), spec)
        for made in spec["new_objects"] + [handle for handle, _, _ in handles]:
            if made.get("library"):          # an object of another room, of this scenario or another's (of either game), with the pictures it needs
                lib = made["library"]
                where = (lib.get("game", game), int(lib.get("scenario", scenario)))
                src = lib["room"].replace(".rdt", ".nbd")
                if (where, src) not in sources:
                    sources[(where, src)] = bh_model.Model(_room_model(archive.Archive(where[0]), where[1], src))
                source, mesh = sources[(where, src)], int(lib["mesh"])
                pictures = None
                if where != (game, scenario):
                    if own_count is None:
                        own_count = picture_count(disc, scenario)
                    pictures = {}
                    for picture in source.mesh_pictures(mesh):
                        if (where, picture) not in brought:
                            brought[(where, picture)] = own_count + len(new_pictures)
                            new_pictures.append(_pack_member(archive.Archive(where[0]), where[1], picture))
                        pictures[picture] = brought[(where, picture)]
                model = bh_model.Model(data)
                model.import_object(source, mesh, pictures=pictures)
                data = model.to_bytes()
            elif made.get("re4"):         # a Resident Evil 4 room object (tools/guest/re4_objects.json), its textures as new pictures
                import outbreak_object
                if own_count is None:
                    own_count = picture_count(disc, scenario)
                geometry = re4_geometry(made["re4"]["object"], _re4_part(made))
                numbers = []
                for k, image in enumerate(geometry["textures"]):
                    if ("re4", made["re4"]["object"], k) not in brought:
                        brought[("re4", made["re4"]["object"], k)] = own_count + len(new_pictures)
                        new_pictures.append(outbreak_object.picture(scenario_templates(disc, scenario), image))
                    numbers.append(brought[("re4", made["re4"]["object"], k)])
                model = bh_model.Model(data)
                outbreak_object.add(model, made["like"], geometry, numbers)
                data = model.to_bytes()
            else:
                data, _ = bh_nbd.clone_object(data, made["like"], None, made.get("geometry"))
        data = bytearray(data)
        ahi = next(c for c in bh_nbd.chunks(bytes(data)) if c[0] == "AHI")
        records = bh_nbd.bone_records(bytes(data), ahi[1], ahi[2])
        carriers = bh_nbd.mesh_bones(bytes(data), ahi[1], ahi[2])      # (the copies too: each copy's new bone names it)
        placed = {**spec.get("scenery", {}), **{str(n): spec["scenery"][str(lever)] for _, n, lever in handles if str(lever) in spec.get("scenery", {})}}
        for number, change in placed.items():
            bh_nbd.set_bone(data, records[carriers[int(number)]], **change)
        if len(data) > ROOM_MODEL_MOST[game]:
            raise ValueError(f"{name} would be {len(data):,} bytes with the objects added; the largest room model known to load in {game} is "
                             f"{ROOM_MODEL_MOST[game]:,} bytes (bigger ones crashed the game or left the room undrawn): take some objects out")
        out[(f"r{scenario:03d}.afs", name)] = bytes(data)
    return out, new_pictures


_re4 = {}


def _lever_handles(base, spec):
    """[(the new object, its number, its lever's number)] of the handles of a room's RE4 levers: each its own room object, after
    every new object of the room (the Studio's numbers stay as they are; `base` the room model's own object count), put where its
    lever is (the scenery change of the lever's number), for the runtime to turn (src/re4_levers.cpp)"""
    made = spec.get("new_objects", [])
    levers = [(base + k, m) for k, m in enumerate(made) if _re4_behaviour(m).get("kind") == "lever"]
    return [({"like": m["like"], "re4": {"object": m["re4"]["object"], "part": "handle"}}, base + len(made) + j, number)
            for j, (number, m) in enumerate(levers)]


def _re4_part(made):
    """the part of an RE4 object a new object is (re4_geometry's `part`): a lever's handle as _lever_handles made it, a lever
    itself its base, anything else whole (None)"""
    return made["re4"].get("part") or ("base" if _re4_behaviour(made).get("kind") == "lever" else None)

# A Resident Evil 4 door put in a room gets a trigger area the runtime's src/re4_objects.cpp looks for: a script zone (tag 12, which
# the game itself only switches on for the script ops 0x157 and 0x167, and only with field 12 at 0 or 1: rdt-format.md) with
# field 12 this mark, 13 the door's object number, 14 its motion's last frame, 15 the frames between samples, 16 their count,
# and from 17 the samples of its turn (1/65536ths of a turn, two to a field, the low half first): RE4's hand-opened door; 39 the sound of it
# kicked or bashed open and 40 its creak (a word of re4_sound.sound_word's, with its frame); field 41 how
# far from the end of the room's walls file the door's 12 wall triangles start (closed, open one way, open the other: two standing
# triangles for each face of each; the open ones stand parked below the room until the door opens: DOOR_PARKED). Field 38 is the
# sound of an enemy's blow rattling it, 39 of it kicked or bashed open, 40 its creak (re4_sound.sound_word's words)
DOOR_MARK = 0x52453444          # "RE4D"
DOOR_HEIGHT = 230               # the wall a door makes, from its foot (RE4's doors are 2299 mm tall)
DOOR_PARKED = -10000            # where a wall that isn't there yet stands (its y), out of everyone's way
DOOR_REACH = 100                # how far in front of and behind the door the action key opens it (room units, centimetres)
DOOR_SAMPLE_STEP = 2

# A Resident Evil 4 window the player goes through (src/re4_windows.cpp, re4_objects.JUMP_OVER: a broken window is jumped over)
# gets a trigger area of the same kind over RE4's scenario field round it: field 12 this mark, 13 the window's object number, 14
# the player's motion (re4_player_motion.JUMP_OVER_MOTION), 15 its last frame, 16 the frames between travel samples, 17 their
# count, 18 how far out from the window the motion base is set (mm), 19 the frames the player is eased onto it, 20 the frame from
# which he may move again, 21 the opening's half width (mm), from 22 the travel samples (x and z millimetres, 16 bits each, x the low half), 39 and 40 its
# feet's sounds (words of re4_sound.sound_word's, each with its frame), and 41 as a door's: where its 4 wall triangles start
WINDOW_MARK = 0x52453457        # "RE4W"
# one area a body: the men's (Leon's motion and travel) and the women's (Ada's)
WINDOW_MARKS = {"leon": WINDOW_MARK, "ada": 0x52453477}     # "RE4W", "RE4w"
WINDOW_SILL = 100               # a window's origin over the floor the player stands on (ExeWindowEvent puts him at y -1000 mm)
WINDOW_SAMPLE_STEP = 5

# A Resident Evil 4 rack (a shelf, a box, the armour, a statue: re4_objects.PUSH) gets a trigger area of the same kind round it:
# field 12 this mark, 13 the rack's object number, 14 the player's first push motion (re4_player_motion.PUSH_MOTIONS, then the
# others in PUSH_ORDER), 15 and 16 the rack's half width and depth (mm, its collision's), 17 the frames between travel samples,
# 18 the four motions' last frames (a byte each, PUSH_ORDER's from the low one), 19 the reach and the enemy check's length
# (mm, 16 bits each), from 20 the travel samples of the four motions one after another (x and z mm, 16 bits each; the push's z
# is the rack's too), and 41 where its 8 wall triangles start: the box's four sides, facing out, listed in every cell of the walls
# file's grid so the runtime can move them with the rack. Field 17's low byte is the frames between samples (RACK_SAMPLE_STEP, or
# more for a body whose samples don't fit), its next the count of the rack's own z samples (mm, 16 bits each, two to a field)
# after the player's, when the rack's motion doesn't go with the push frame by frame (0: it moves with the push's z)
RACK_MARK = 0x52453452          # "RE4R"
RACK_MARKS = {"leon": RACK_MARK, "ada": 0x52453472}         # "RE4R", "RE4r": one area a body, as a window has
RACK_SAMPLE_STEP = 6
RACK_SAMPLE_STEP_MOST = 10

# A Resident Evil 4 crank (re4_objects.CRANK) gets a trigger area of the same kind over r202's own (its AEV area 2, turned and
# moved with the crank): field 12 this mark, 13 the crank's object number, 14 the player's crank motion
# (re4_player_motion.CRANK_MOTION), 15 the motion's last frame, 16 the frames between the crank's turn samples, 17 their
# count, 18 the game's flag set once it's turned all the way (0 none; the Studio's flag n is the game's 200 + n - 1, rules.js's
# FLAG_BASE), 19 how far it raises (mm, r202's wall), 20 and 21 where the player stands (crank-local x and z mm, floats), 22 his
# turn against the crank's (radians, a float), 23 and 24 the eight speeds (frames a game frame, in quarters, a byte each), 25 the
# point in front of the player the area tests (mm), from 26 the crank's turn samples (radians, floats), 37 and 38 the sounds
# played as the player's motion crosses the three frames (a byte each) in 39, 40 the sound once it's all the way round (each
# sound a word of re4_sound.sound_word's)
CRANK_MARK = 0x5245344B         # "RE4K"
# and a second area, the crank's camera (RE4's r202 cut 3, crank-local): field 12 this mark, 13 the crank's object number, 14
# the key count, from 15 eight fields a key: its frame, the eye and the point looked at (x, y, z mm, floats) and the field of
# view (degrees, a float)
CRANK_CAMERA_MARK = 0x52453456  # "RE4V"
CRANK_SAMPLE_STEP = 16
FLAG_BASE = 200

# A Resident Evil 4 lever (re4_objects.LEVER, cEmSwitch) gets a trigger area of the same kind round it, as far out each way as
# RE4's reach: field 12 this mark, 13 the lever's object number (its base), 14 its handle's (_lever_handles), 15 the game's flag
# set while it's down (0 none; FLAG_BASE as a crank's), 16 its mode (0 RE4's toggle, re4_objects.LEVER["springs_back"]: it swings
# back open once down, the flag staying set), 17 the handle's turn down and 18 its step a frame (radians, floats), 19 the reach
# and 20 the height test (mm: emSwitchOperationActEvtCk's Ck_dis and its 1000 over the player's feet), 21 and 22 the facing and
# front ranges (radians, floats), 40 its sound (a sound word), 41 as a door's (no walls)
LEVER_MARK = 0x5245344C         # "RE4L"

# A Resident Evil 4 floor switch (re4_objects.FLOOR_SWITCH, r212's plates) gets a trigger area of the same kind, r212's own area
# for its plate moved and turned with it: field 12 this mark, 13 the plate's object number, 14 the game's flag set for good once
# every floor switch of the room with that flag is pressed at once (0 none; FLAG_BASE as a crank's), 15 how far a pressed plate
# sinks (mm), 16 the area's height over its floor (mm), 17 its floor (the room's y, centimetres, a float), 37 and 38 how many
# triangles the plate's step is and where they start in the ground file (counted from its end as field 41's walls are: the
# ground under the plate and its ramps is cut away and the step laid over it, _floor_switch_step, for the runtime to sink its top
# with the plate), 39 and 40 its sounds pressed and let go (sound words), 41 as a door's (no walls)
FLOOR_SWITCH_MARK = 0x52453450  # "RE4P"


def re4_boxes_as_enemies(game, scenario, edits):
    """The edits with each Resident Evil 4 breakable box among the rooms' new objects (tools/guest/re4_as_enemy.ETC_BOXES: RE4
    makes them enemies, cEmBox, as src/re4_box.cpp does) taken out of the objects and put in where it stood as a new enemy: a copy
    of the scenario's first zombie with the box for its body (and so its brain), dropping the object's item ("re4": "item":
    [RE4's ITEM_ID, count], none without) when broken. The room's objects after it are numbered one less (their places,
    `scenery`, kept with them)"""
    import copy
    import math

    import bh_enemies
    import bh_model
    import re4_as_enemy

    boxes = {b: m for m, b in re4_as_enemy.ETC_BOXES.items()}
    if not any(boxes.get(o.get("re4", {}).get("object", "") + ".bin") for spec in edits.get("rooms", {}).values()
               for o in spec.get("new_objects", [])):
        return edits
    edits = copy.deepcopy(edits)
    like = next(e for e in bh_enemies.Enemies(game, scenario).enemies if e.id == 1)
    for file, spec in edits.get("rooms", {}).items():
        made = spec.get("new_objects", [])
        gone = [k for k, o in enumerate(made) if boxes.get(o.get("re4", {}).get("object", "") + ".bin")]
        if not gone:
            continue
        base = len(bh_model.Model(_room_model(archive.Archive(game), scenario, file.replace(".rdt", ".nbd"))).meshes())
        scenery = spec.get("scenery", {})
        for k in gone:
            o = made[k]
            change = scenery.get(str(base + k))
            if change is None:
                raise ValueError(f"{file}: the RE4 box (object {base + k}) has no place")
            (x, y, z), turn = change["offset"], change.get("rotation", [0, 0, 0])[1]
            enemy = {"like": like.number, "variant": 0, "position": [round(x), round(y), round(z)],
                     "facing": round(turn / (2 * math.pi) * 65536) % 65536, "id": like.id, "class": like.kind,
                     "modes": like.modes, "hp_tier": like.hp_tier, "body": f"{boxes[o['re4']['object'] + '.bin']}:0"}
            if o["re4"].get("item"):
                enemy["re4_item"] = list(o["re4"]["item"])
            spec.setdefault("new_enemies", []).append(enemy)
        renumbered = {}
        for key, change in scenery.items():
            k = int(key) - base
            if k < 0:
                renumbered[key] = change
            elif k not in gone:
                renumbered[str(int(key) - sum(1 for g in gone if g < k))] = change
        spec["scenery"] = renumbered
        spec["new_objects"] = [o for k, o in enumerate(made) if k not in gone]
    return edits


def re4_object_areas(game, scenario, edits):
    """The edits with trigger areas and walls added for the Resident Evil 4 doors and windows among the rooms' new objects, where
    each object stands (the scenery change of its number: the room model's own objects first, then the copies in order, as
    grown_models adds them). Each object's field 41 is where its wall triangles start, counted from the end of the room's walls
    file, so it's set once all of the room's walls are known"""
    import bh_collision
    import bh_model

    rooms = {}
    for file, spec in edits.get("rooms", {}).items():
        made = [(k, m, _re4_behaviour(m)) for k, m in enumerate(spec.get("new_objects", []))]
        made = [(k, m, b) for k, m, b in made if b.get("kind") in ("door", "window", "rack", "crank", "lever", "floor switch")]
        if not made:
            continue
        base = len(bh_model.Model(_room_model(archive.Archive(game), scenario, file.replace(".rdt", ".nbd"))).meshes())
        handles = {lever: number for _, number, lever in _lever_handles(base, spec)}
        template = _area_template(game, scenario, 12)
        new_areas, walls, ground, cuts = [], [], [], []
        for k, m, behaviour in made:
            number = base + k
            change = spec.get("scenery", {}).get(str(number))
            if change is None:
                raise ValueError(f"{file}: the RE4 {behaviour['kind']} (object {number}) has no place")
            place = (change["offset"], change.get("rotation", [0, 0, 0])[1])
            if behaviour["kind"] == "crank":
                areas, own = _crank_area(m["re4"], number, place, template)
            elif behaviour["kind"] == "lever":
                areas, own = _lever_area(m["re4"], number, handles[number], place, template)
            elif behaviour["kind"] == "floor switch":
                areas, own = _floor_switch_area(m["re4"], number, place, template)
                outline, step = _floor_switch_step(m["re4"]["object"], place)
                areas[0]["fields"]["38"] = len(ground)        # the start, from the front for now
                areas[0]["fields"]["37"] = len(step)
                cuts.append(outline)
                ground += [{"flags": t.flags, "p": t.p} for t in step]
            else:
                areas, own = {"door": _door_area, "window": _window_areas, "rack": _rack_area}[behaviour["kind"]](m["re4"]["object"], number, place, template)
            for area in areas:
                area["fields"]["41"] = len(walls)        # the start, from the front for now
            new_areas += areas
            walls += own
        for area in new_areas:
            area["fields"]["41"] = len(walls) - area["fields"]["41"]
            if area["fields"].get("12") == FLOOR_SWITCH_MARK:
                area["fields"]["38"] = len(ground) - area["fields"]["38"]
        collision = {**spec.get("collision", {}), "walls_after": spec.get("collision", {}).get("walls_after", []) + walls}
        if ground:
            collision.update({"ground_cuts": spec.get("collision", {}).get("ground_cuts", []) + cuts,
                              "ground_after": spec.get("collision", {}).get("ground_after", []) + ground})
        rooms[file] = {**spec, "new_areas": list(spec.get("new_areas", [])) + new_areas, "collision": collision}
    return {**edits, "rooms": {**edits.get("rooms", {}), **rooms}}


def _re4_behaviour(made):
    return _re4_item(made["re4"]["object"]).get("behaviour", {}) if made.get("re4") else {}


def _turned(origin, turn, x, z):
    """the room's (x, z) of the object-local (x, z): turned as bh_nbd turns a bone about y (x cos + z sin, -x sin + z cos)"""
    import math

    ox, _, oz = origin
    return [round(ox + x * math.cos(turn) + z * math.sin(turn)), round(oz - x * math.sin(turn) + z * math.cos(turn))]


def _packed(values):
    """16-bit values two to a field, the low half first, as signed 32-bit fields"""
    words = [(values[i] & 0xFFFF) | ((values[i + 1] & 0xFFFF) << 16 if i + 1 < len(values) else 0) for i in range(0, len(values), 2)]
    return [w - (1 << 32) if w >= 1 << 31 else w for w in words]


def _door_area(name, number, place, template):
    """([the door's trigger area], its 12 wall triangles)"""
    import math

    (ox, oy, oz), turn = place
    last, swing = _re4_door_swing()
    packed = _packed([round(a / (2 * math.pi) * 65536) for a in swing])
    if 17 + len(packed) > 41:
        raise ValueError(f"the door's motion takes {len(packed)} fields, more than an area holds")
    width = -min(p[0] for p in re4_geometry(name)["positions"])
    # the area round the door's leaf (from its hinge, x 0, to -width) and DOOR_REACH either side
    corners = [(-width, -DOOR_REACH), (-width, DOOR_REACH), (0, DOOR_REACH), (0, -DOOR_REACH)]
    fields = {"12": DOOR_MARK, "13": number, "14": last, "15": DOOR_SAMPLE_STEP, "16": len(swing)}
    fields.update({str(17 + i): v for i, v in enumerate(packed)})
    fields.update({str(i): 0 for i in range(17 + len(packed), 41)})
    if 17 + len(packed) > 38:
        raise ValueError(f"the door's motion takes {len(packed)} fields, past its sounds' fields 38 to 40")
    fields["40"] = _re4_sound(_door_creak(name))
    fields["39"] = _re4_sound(_door_bashed(name, "kicked"))
    fields["38"] = _re4_sound(_door_bashed(name, "shocked"))
    area = {"like": template, "quad": [_turned((ox, oy, oz), turn, x, z) for x, z in corners], "height": [round(oy), round(oy) + 220],
            "fields": fields}
    return [area], _door_walls((ox, oy, oz), turn, width, swing[-1])


def _door_creak(name):
    """(bank, block, number, frame) of the door's creak (re4_objects.DOOR_CREAK, by its type)"""
    import re4_objects

    creak = re4_objects.DOOR_CREAK
    number = creak["types"].get(_re4_item(name)["behaviour"].get("door_type"), creak["else"])
    return creak["bank"], creak["block"], number, creak["frame"]


def _door_bashed(name, how):
    """(bank, block, number, frame 0) of the sound of the door kicked or bashed open (`how` "kicked": re4_objects.DOOR_KICKED) or
    rattled by a blow that doesn't open it ("shocked": DOOR_SHOCKED), by its type"""
    import re4_objects

    table, kind = {"kicked": re4_objects.DOOR_KICKED, "shocked": re4_objects.DOOR_SHOCKED}[how], _re4_item(name)["behaviour"].get("door_type")
    if kind in table["room_types"]:
        return (_room_bank(name), *table["room_types"][kind], 0)
    return "pl00.snd", table["block"], table["types"].get(kind, table["else"]), 0


def _room_bank(name):
    """the room sound bank (rNNN.snd) of an RE4 object's room: the first room it's in"""
    return _re4_item(name)["rooms"][0].replace(".dat", ".snd")


def _re4_sound(sound):
    """the runtime's word of a sound (re4_sound.sound_word), the sound checked to be in its bank"""
    import re4_enemies
    import re4_sound

    bank, block, number, frame = sound
    if ("bank", bank) not in _re4:
        _re4[("bank", bank)] = re4_sound.blocks(next(node for n, node in re4_enemies.Packs(re4_disc()).members if n == bank and node.size).read())
    blocks = _re4[("bank", bank)]
    if block not in blocks or re4_sound.sit(blocks[block], number) is None:
        raise ValueError(f"{bank} has no sound {number:#x} in block {block}")
    return re4_sound.sound_word(bank, block, number, frame)


def re4_sound_files(edits):
    """the RE4 sound banks the rooms' RE4 objects play from (their .snd files)"""
    import re4_objects

    files = set()
    for spec in edits.get("rooms", {}).values():
        for m in spec.get("new_objects", []):
            kind = _re4_behaviour(m).get("kind")
            if kind == "door":
                files.update({re4_objects.DOOR_CREAK["bank"], *(_door_bashed(m["re4"]["object"], how)[0] for how in ("kicked", "shocked"))})
            elif kind in ("window", "rack"):
                files.add(_room_bank(m["re4"]["object"]))
            elif kind == "crank":
                files.add(re4_objects.CRANK["sounds"]["bank"])
            elif kind == "lever":
                files.add(_room_bank(m["re4"]["object"]))
            elif kind == "floor switch":
                files.add(_re4_item(m["re4"]["object"])["behaviour"]["sounds"]["bank"])
    return files


def re4_effects_written(wanted):
    """[a report line] once RE4's effects (the Ganado's, em10.dat's, and the common ones, Core.dat's: tools/guest/re4_effects.py)
    are written into the RE4 pack's effects folder, which the runtime plays them from (src/re4_effects_game.h), when the build has
    RE4 enemies or weapons (`wanted`)"""
    if not wanted:
        return []
    import bh_enemy_brains
    import re4_effects
    import re4_enemies

    folder = bh_enemy_brains.pack_folder()
    re4_effects.write_pack(re4_enemies.Packs(re4_disc()), folder, re4_effects.PLAYED_PACKS)
    return [f"RE4 effects: {', '.join(re4_effects.PLAYED_PACKS)} written to {folder}/effects"]


def leon_built():
    """Whether the game this Studio plays (build/) has Leon in it: CMakeLists.txt's option OO_LEON"""
    cache = ROOT / "build" / "CMakeCache.txt"
    return cache.exists() and re.search(r"^OO_LEON:BOOL=(ON|1|TRUE|YES)$", cache.read_text(), re.M | re.I) is not None


def re4_leon_members(game):
    """((re4_leon.members' members and bank motions), [a report line]) for a File 1 build: laid in this build's patch, File 1 doesn't lay his own over it
    (src/leon.h's Patch). Nothing unless the game is built with him (CMakeLists.txt's OO_LEON)"""
    import re4_leon

    if game != "file1" or not leon_built():
        return ({}, {}), []
    try:
        disc = re4_disc()
    except ValueError as error:     # (a build without RE4 is a build: he's left off the select, and the report says why)
        return ({}, {}), [f"Leon: not on the select ({error})"]
    return re4_leon.cached_members(disc), ["Leon: on the select"]


def with_leon_motions(members, leon_motions):
    """`members` with Leon's motions (re4_leon.bank_motions) added to the banks this build lays itself (its RE4 motions':
    re4_player_motion.character_banks), whose bytes replace his patch's"""
    import re4_player_motion

    out = dict(members)
    for name, added in leon_motions.items():
        key = ("romdata.afs", name)
        if key in out:
            out[key] = re4_player_motion.with_motions(out[key], added, name)
    return out


def re4_sounds_written(edits):
    """[a report line] once the rooms' RE4 objects' sound banks are written to the RE4 pack's sound folder (bh_enemy_brains.pack_folder,
    which the runtime reads them from: src/re4_pack.h)"""
    files = re4_sound_files(edits)
    if not files:
        return []
    import bh_enemy_brains
    import re4_enemies

    folder = bh_enemy_brains.pack_folder()
    import re4_sound

    re4_sound.write_pack(re4_enemies.Packs(re4_disc()), folder, files)
    return [f"RE4 sounds: {', '.join(sorted(files))} written to {folder}/sound"]


def _window_areas(name, number, place, template):
    """([the window's trigger areas, one a body: WINDOW_MARKS], its 4 wall triangles)"""
    import re4_objects
    import re4_player_motion

    (ox, oy, oz), turn = place
    behaviour = _re4_item(name)["behaviour"]
    floor = oy - WINDOW_SILL
    # RE4's scenario field round the window (cEmWindow::init): x +-500 by z +-1000 mm
    corners = [(x * re4_objects.WINDOW_FIELD_X / 10, z * re4_objects.WINDOW_FIELD_Z / 10) for x, z in ((-1, -1), (-1, 1), (1, 1), (1, -1))]
    jump = re4_objects.JUMP_OVER
    areas = []
    for body, mark in WINDOW_MARKS.items():
        last, travel = _re4_jump_over_travel(body)
        if 22 + len(travel) > 39:
            raise ValueError(f"the jump over's travel takes {len(travel)} fields, past its sounds' fields 39 and 40")
        fields = {"12": mark, "13": number, "14": re4_player_motion.JUMP_OVER_MOTION, "15": last, "16": WINDOW_SAMPLE_STEP,
                  "17": len(travel), "18": round(jump["base_mm"]), "19": jump["ease_frames"], "20": jump["free_from"][body],
                  "21": round(behaviour["size_mm"][0] / 2)}       # the opening's half width (mm), for the enemies (src/re4_objects.h)
        fields.update({str(22 + i): _packed([round(x), round(z)])[0] for i, (x, z) in enumerate(travel)})
        fields.update({str(i): 0 for i in range(22 + len(travel), 41)})
        for field, sound in zip(("39", "40"), jump["sounds"]):
            fields[field] = _re4_sound((_room_bank(name), sound["block"], sound["number"], sound["frame"]))
        areas.append({"like": template, "quad": [_turned((ox, oy, oz), turn, x, z) for x, z in corners],
                      "height": [round(floor), round(floor) + 220], "fields": fields})
    # the window's wall: RE4's collision box across it (cEmWindow::init: half of sizeX plus the frame each way), from the floor to
    # the model's top (the wall under its sill is the room's in RE4; here the window stands on its own)
    half = (behaviour["size_mm"][0] / 2 + behaviour["frame_mm"]) / 10
    top = oy + max(p[1] for p in re4_geometry(name)["positions"])
    return areas, _plane_walls(_turned((ox, oy, oz), turn, -half, 0), _turned((ox, oy, oz), turn, half, 0), [floor, top])


def _rack_area(name, number, place, template):
    """([the rack's trigger areas, one a body: RACK_MARKS], its 8 wall triangles)"""
    import bh_collision
    import re4_objects
    import re4_player_motion

    (ox, oy, oz), turn = place
    behaviour = _re4_item(name)["behaviour"]
    half_x, half_z = (v / 10 for v in behaviour["half_mm"])
    push = re4_objects.PUSH
    areas = []
    for body, mark in RACK_MARKS.items():
        # the closest sampling whose samples fit before the sound's field 40 (the rack's own z two to a field)
        for step in range(RACK_SAMPLE_STEP, RACK_SAMPLE_STEP_MOST + 1):
            travels, rack = _re4_push_travels(body, step)
            samples = [sample for _, travel in travels for sample in travel]
            if 20 + len(samples) + (len(rack) + 1) // 2 <= 40:
                break
        else:
            raise ValueError(f"{body}'s push's travel doesn't fit before its sound's field 40 at any step to {RACK_SAMPLE_STEP_MOST}")
        lasts = [last for last, _ in travels]
        fields = {"12": mark, "13": number, "14": re4_player_motion.PUSH_MOTIONS, "15": round(behaviour["half_mm"][0]),
                  "16": round(behaviour["half_mm"][1]), "17": step | len(rack) << 8,
                  "18": _packed([lasts[0] | lasts[1] << 8, lasts[2] | lasts[3] << 8])[0],
                  "19": _packed([round(push["reach_mm"]), round(push["sand_mm"])])[0]}
        fields.update({str(20 + i): _packed([round(x), round(z)])[0] for i, (x, z) in enumerate(samples)})
        rack_at = 20 + len(samples)
        fields.update({str(i): 0 for i in range(rack_at, 41)})
        fields.update({str(rack_at + i // 2): _packed([round(z) for z in rack[i:i + 2]] + [0] * (i + 2 - len(rack)))[0]
                       for i in range(0, len(rack), 2)})
        fields["40"] = _re4_sound((_room_bank(name), push["sound"]["block"], push["sound"]["number"], 0))
        areas.append(fields)
    reach = push["reach_mm"] / 10 + half_x
    corners = [(-reach, -reach), (-reach, reach), (reach, reach), (reach, -reach)]
    quad = [_turned((ox, oy, oz), turn, x, z) for x, z in corners]
    # its box's four sides (the collision RE4 gives it), each facing out, from its foot to its height
    box = [_turned((ox, oy, oz), turn, x, z) for x, z in ((-half_x, -half_z), (half_x, -half_z), (half_x, half_z), (-half_x, half_z))]
    y = [oy, oy + behaviour["height_mm"] / 10]
    walls = []
    for i in range(4):
        a, b = box[i], box[(i + 1) % 4]
        mid = ((a[0] + b[0]) / 2 - ox, (a[1] + b[1]) / 2 - oz)
        length = (mid[0] ** 2 + mid[1] ** 2) ** 0.5
        walls += [{"flags": t.flags, "p": t.p, "everywhere": True}
                  for t in bh_collision.wall_triangles({"a": tuple(a), "b": tuple(b), "y": y, "flags": 0x2F0000, "n": (mid[0] / length, mid[1] / length)})]
    return [{"like": template, "quad": quad, "height": [round(oy), round(oy) + 220], "fields": fields} for fields in areas], walls


def _crank_area(made, number, place, template):
    """([the crank's trigger area, its camera's area], no walls); `made` the new object's re4 entry: {"object", "flag"?: the Studio's
    flag it sets, "camera"?: "room" for none of RE4's}"""
    import struct as _struct

    import re4_objects
    import re4_player_motion

    (ox, oy, oz), turn = place
    behaviour = _re4_item(made["object"])["behaviour"]
    crank = re4_objects.CRANK
    last, turns = _re4_crank_turn()
    if 26 + len(turns) > 41:
        raise ValueError(f"the crank's turn takes {len(turns)} fields, more than an area holds")
    as_field = lambda f: _struct.unpack("<i", _struct.pack("<f", f))[0]
    quarters = [round(v * 4) for v in behaviour["speeds"]]
    flag = made.get("flag")
    fields = {"12": CRANK_MARK, "13": number, "14": re4_player_motion.CRANK_MOTION, "15": last, "16": CRANK_SAMPLE_STEP,
              "17": len(turns), "18": FLAG_BASE + flag - 1 if flag else 0, "19": round(crank["rise_mm"]),
              "20": as_field(crank["stand_mm"][0]), "21": as_field(crank["stand_mm"][1]), "22": as_field(crank["turn"]),
              "23": _packed([quarters[0] | quarters[1] << 8, quarters[2] | quarters[3] << 8])[0],
              "24": _packed([quarters[4] | quarters[5] << 8, quarters[6] | quarters[7] << 8])[0], "25": round(crank["front_mm"])}
    fields.update({str(26 + i): as_field(t) for i, t in enumerate(turns)})
    fields.update({str(i): 0 for i in range(26 + len(turns), 42)})
    if 26 + len(turns) > 37:
        raise ValueError(f"the crank's turn takes {len(turns)} fields, past its sounds' fields 37 to 40")
    sounds = crank["sounds"]
    bank = (sounds["bank"], sounds["block"])
    fields["37"] = _re4_sound((*bank, sounds["turn"][0], 0))
    fields["38"] = _re4_sound((*bank, sounds["turn"][1], 0))
    fields["39"] = sounds["turn_frames"][0] | sounds["turn_frames"][1] << 8 | sounds["turn_frames"][2] << 16
    fields["40"] = _re4_sound((*bank, sounds["done"], 0))
    floor = oy - behaviour["axle_mm"] / 10
    quad = [_turned((ox, oy, oz), turn, x / 10, z / 10) for x, z in behaviour["trigger_mm"]]
    keys = behaviour["camera"]
    if 15 + 8 * len(keys) > 41:
        raise ValueError(f"the crank's camera has {len(keys)} keys, more than an area holds")
    camera = {"12": CRANK_CAMERA_MARK, "13": number, "14": len(keys)}
    for k, key in enumerate(keys):
        values = [key["frame"], *map(as_field, key["eye_mm"]), *map(as_field, key["look_mm"]), as_field(key["fov"])]
        camera.update({str(15 + 8 * k + i): v for i, v in enumerate(values)})
    camera.update({str(i): 0 for i in range(15 + 8 * len(keys), 41)})
    height = [round(floor), round(floor) + 220]
    own = [{"like": template, "quad": quad, "height": height, "fields": fields}]
    if made.get("camera") == "room":          # the builder kept the room's own camera (the Studio's inspector)
        return own, []
    return own + [{"like": template, "quad": quad, "height": height, "fields": camera}], []


def _lever_area(made, number, handle, place, template):
    """([the lever's trigger area], no walls); `made` the new object's re4 entry: {"object", "flag"?: the Studio's flag set while
    it's down, "springs"?: true when it swings back open (RE4's setAutoOpen)}"""
    import struct as _struct

    import re4_objects

    (ox, oy, oz), turn = place
    lever = re4_objects.LEVER
    as_field = lambda f: _struct.unpack("<i", _struct.pack("<f", f))[0]
    flag = made.get("flag")
    fields = {"12": LEVER_MARK, "13": number, "14": handle, "15": FLAG_BASE + flag - 1 if flag else 0,
              "16": lever["springs_back"] if made.get("springs") else 0, "17": as_field(lever["closed_turn"]),
              "18": as_field(lever["turn_step"]), "19": round(lever["reach_mm"]), "20": round(lever["height_mm"]),
              "21": as_field(lever["facing_range"]), "22": as_field(lever["front_range"])}
    fields.update({str(i): 0 for i in range(23, 41)})
    fields["40"] = _re4_sound((_room_bank(made["object"]), lever["sound"]["block"], lever["sound"]["number"], 0))
    reach = lever["reach_mm"] / 10
    quad = [_turned((ox, oy, oz), turn, x, z) for x, z in ((-reach, -reach), (-reach, reach), (reach, reach), (reach, -reach))]
    floor = oy - lever["lift_mm"] / 10
    return [{"like": template, "quad": quad, "height": [round(floor), round(floor) + 220], "fields": fields}], []


def _floor_switch_area(made, number, place, template):
    """([the floor switch's trigger area], no walls); `made` the new object's re4 entry: {"object", "flag"?: the Studio's flag
    set once every floor switch of the room with it is pressed at once}"""
    import struct as _struct

    (ox, oy, oz), turn = place
    item = _re4_item(made["object"])
    behaviour = item["behaviour"]
    sounds = behaviour["sounds"]
    lowest = min(p[1] for p in re4_geometry(made["object"])["positions"])
    floor = oy + lowest          # (it stands on the floor: _re4_lift)
    as_field = lambda f: _struct.unpack("<i", _struct.pack("<f", f))[0]
    flag = made.get("flag")
    fields = {"12": FLOOR_SWITCH_MARK, "13": number, "14": FLAG_BASE + flag - 1 if flag else 0, "15": round(behaviour["sink_mm"]),
              "16": round(behaviour["height_mm"]), "17": as_field(floor)}
    fields.update({str(i): 0 for i in range(18, 41)})
    fields["39"] = _re4_sound((sounds["bank"], sounds["block"], sounds["pressed"], 0))
    fields["40"] = _re4_sound((sounds["bank"], sounds["block"], sounds["released"], 0))
    quad = [_turned((ox, oy, oz), turn, x / 10, z / 10) for x, z in behaviour["quad_mm"]]
    return [{"like": template, "quad": quad, "height": [round(floor), round(floor) + 220], "fields": fields}], []


# Outbreak lets nobody step up onto higher ground: the bar's floor behind the counter (20 cm up) is reached by ramps 50 cm long
# (g0010100.bin), and Kevin walking at a plate's 6.4 cm step stopped at its edge. So a plate's step gets ramps of that slope
STEP_SLOPE = 20 / 50


def _floor_switch_step(name, place):
    """([(x, z)] * 4 the ground cut away, [bh_collision.Triangle] the plate's step) in the room: its top as high as the plate
    standing on the floor, a ramp of STEP_SLOPE down from each side and a piece at each corner between two ramps, for the
    runtime to sink the top with the plate (as r212's plate over its pit is walked on). File 1's ground is at the height people
    stand at (the bar's floor behind the counter is at y 20, and Kevin stands at 20 there)"""
    import bh_collision

    (ox, oy, oz), turn = place
    positions = re4_geometry(name)["positions"]
    x0, x1 = min(p[0] for p in positions), max(p[0] for p in positions)
    z0, z1 = min(p[2] for p in positions), max(p[2] for p in positions)
    height = max(p[1] for p in positions)
    run = height / STEP_SLOPE

    def room(x, z, y):
        rx, rz = _turned((ox, oy, oz), turn, x, z)
        return (rx, oy + y, rz)

    top = [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
    # each side's outward direction, plate-local: the corners run round counter-clockwise from (x0, z0), the outside on the right
    out_of = [(0, -1), (1, 0), (0, 1), (-1, 0)]
    pieces = [[room(*top[0], height), room(*top[1], height), room(*top[2], height)],
              [room(*top[0], height), room(*top[2], height), room(*top[3], height)]]
    for i in range(4):
        (ax, az), (bx, bz) = top[i], top[(i + 1) % 4]
        (nx, nz), (mx, mz) = out_of[i], out_of[(i + 1) % 4]
        outer_a, outer_b = (ax + nx * run, az + nz * run), (bx + nx * run, bz + nz * run)
        pieces += [[room(ax, az, height), room(bx, bz, height), room(*outer_b, 0)],
                   [room(ax, az, height), room(*outer_b, 0), room(*outer_a, 0)]]
        corner, next_side = (outer_b[0] + mx * run, outer_b[1] + mz * run), (bx + mx * run, bz + mz * run)
        pieces += [[room(bx, bz, height), room(*outer_b, 0), room(*corner, 0)],
                   [room(bx, bz, height), room(*corner, 0), room(*next_side, 0)]]
    outline = [tuple(_turned((ox, oy, oz), turn, x, z)) for x, z in
               [(x0 - run, z0 - run), (x1 + run, z0 - run), (x1 + run, z1 + run), (x0 - run, z1 + run)]]
    return outline, [bh_collision.upward(t) for t in pieces]


def _plane_walls(a, b, y):
    """the 4 wall triangles ({"flags", "p"}) of an upright wall from a to b ((x, z)) between the heights y, facing both ways (a
    wall stops people on the side its normal points to: rdt-format.md)"""
    import math

    import bh_collision

    length = math.hypot(b[0] - a[0], b[1] - a[1])
    normal = (-(b[1] - a[1]) / length, (b[0] - a[0]) / length)
    out = []
    for n in (normal, (-normal[0], -normal[1])):
        out += [{"flags": t.flags, "p": t.p} for t in bh_collision.wall_triangles({"a": tuple(a), "b": tuple(b), "y": y, "flags": 0x2F0000, "n": n})]
    return out


def re4_player_motions(game, edits, re4_enemies_chosen=False):
    """{(pack, member): bytes} of every character's motion banks with RE4's motions in them, Leon's for the men and Ada's for the
    women (re4_player_motion.character_banks), when a room has an RE4 object the player works or the build gave enemies RE4
    bodies or brains: the runtime plays them as he or she uses an object (src/re4_objects.cpp) and as an RE4 enemy holds him
    (src/re4_enemies.cpp's HoldPlayer: the Ganado's grabs, the chainsaw, the Colmillos' pin)"""
    uses_object = any(_re4_behaviour(m).get("kind") in ("door", "window", "rack", "crank")
                      for spec in edits.get("rooms", {}).values() for m in spec.get("new_objects", []))
    if not uses_object and not re4_enemies_chosen:
        return {}
    if "character banks" not in _re4:
        import re4_enemies
        import re4_player_motion
        _re4["character banks"] = re4_player_motion.character_banks(game, re4_enemies.Packs(re4_disc()))
    return _re4["character banks"]


def _door_walls(hinge, turn, width, last_turn):
    """The 12 wall triangles of a door ({"flags", "p"}): the leaf closed, swung open toward its -z side, swung toward its +z side;
    each a wall facing both ways (a wall stops people on the side its normal points to: rdt-format.md). The leaf runs from the hinge
    along the door's -x; the open leaf is turned as src/re4_doors.cpp turns it (the motion's last turn, mirrored for the +z side)"""
    import math

    hx, hy, hz = hinge
    row0 = (math.cos(turn), -math.sin(turn))      # the door's x and z axes in the room (bh_nbd turns a bone so about y)
    row2 = (math.sin(turn), math.cos(turn))
    out = []
    for a, parked in ((0.0, False), (last_turn, True), (-last_turn, True)):
        x_axis = (math.cos(a) * row0[0] - math.sin(a) * row2[0], math.cos(a) * row0[1] - math.sin(a) * row2[1])
        end = (hx - width * x_axis[0], hz - width * x_axis[1])
        y = [DOOR_PARKED, DOOR_PARKED + DOOR_HEIGHT] if parked else [hy, hy + DOOR_HEIGHT]
        out += _plane_walls((hx, hz), end, y)
    return out


def _area_template(game, scenario, tag):
    """{"room", "i"} of an area of `tag` to copy: the scenario's own first, else any room's of the game"""
    found = None
    for pack, member, node in rdt.rooms(game):
        for i, a in enumerate(rdt.Room(node.read()).areas):
            if a.tag == tag:
                if int(pack[1:4]) == scenario:
                    return {"room": member, "i": i}
                found = found or {"room": member, "i": i}
    if found is None:
        raise ValueError(f"{game} has no area of tag {tag} to copy")
    return found


def _re4_lift(item):
    """{"lift": centimetres} for an object that stands over the floor it's put on (the Library puts its lowest point that far up):
    a window's origin WINDOW_SILL up, a crank's axle its catalogue's axle_mm up, a lever's origin (its plate's middle) LEVER's lift_mm (a floor switch stands on the floor: r212's sits in a pit Outbreak's rooms
    don't have, so here its own step is walked on: _floor_switch_step)"""
    kind = item.get("behaviour", {}).get("kind")
    if kind == "window":
        return {"lift": WINDOW_SILL}
    if kind == "crank":
        lowest = min(p[1] for p in re4_geometry(item["name"])["positions"])
        return {"lift": round(item["behaviour"]["axle_mm"] / 10 + lowest, 1)}
    if kind == "lever":
        import re4_objects
        lowest = min(p[1] for p in re4_geometry(item["name"])["positions"])
        return {"lift": round(re4_objects.LEVER["lift_mm"] / 10 + lowest, 1)}
    return {}


def _re4_item(name):
    re4_geometry(name)
    return _re4["catalog"][name]


def _re4_jump_over_travel(body):
    """(last frame, [(x, z) mm]) of the body's jump over a window (re4_objects.JUMP_OVER, travel), every WINDOW_SAMPLE_STEP frames;
    its sequence (Leon's 0x56, Ada's 0x54) has to step it a frame at a time"""
    key = ("jump over", body)
    if key not in _re4:
        import re4_enemies
        import re4_objects
        import re4_player_motion
        packs = re4_enemies.Packs(re4_disc())
        motion = re4_objects.JUMP_OVER["motion"][body]
        sequence = re4_player_motion.pack_entries(packs, re4_player_motion.BODIES[body]["pack"])[motion + 1 - re4_player_motion.BODIES[body]["less"]]
        if sequence[0] != "SEQ" or re4_objects.sequence_speed(sequence[1]) != 1.0:
            raise ValueError(f"{body}'s jump over isn't stepped a frame at a time by its sequence")
        _re4[key] = re4_objects.travel(re4_player_motion.body_motion(packs, body, motion), WINDOW_SAMPLE_STEP)
    return _re4[key]


def _re4_push_travels(body, step):
    """([(last frame, [(x, z) mm])] of the body's push motions in re4_player_motion.PUSH_ORDER (re4_objects.travel), every `step`
    frames; [the rack's own z (mm), as often] while it's pushed, or [] when it's the push's own z). The rack's motion (the body's
    pack's 0x59, played with the push: pl_R1_ObjPush) has to travel straight ahead, as far as the push does: Leon's goes with his
    push frame by frame, Ada's ends where hers does but not on the way (she sways back and forth)"""
    key = ("push", body, step)
    if key not in _re4:
        import re4_enemies
        import re4_objects
        import re4_player_motion
        packs = re4_enemies.Packs(re4_disc())
        travel = lambda decomp, every: re4_objects.travel(re4_player_motion.body_motion(packs, body, decomp), every)
        out = [travel(re4_objects.PUSH["motions"][name], step) for name in re4_player_motion.PUSH_ORDER]
        player, rack = travel(re4_objects.PUSH["motions"]["push"], 1), travel(re4_objects.PUSH["rack_motion"], 1)
        if player[0] != rack[0] or any(abs(r[0]) > 1.0 for r in rack[1]) or abs(player[1][-1][1] - rack[1][-1][1]) > 1.0:
            raise ValueError(f"the rack's push motion doesn't travel straight ahead as far as {body}'s does")
        if all(abs(p[1] - r[1]) <= 1.0 for p, r in zip(player[1], rack[1])):
            _re4[key] = out, []
        else:
            _re4[key] = out, [z for _, z in travel(re4_objects.PUSH["rack_motion"], step)[1]]
    return _re4[key]


def _re4_crank_turn():
    """(last frame, [the crank's turn, radians]) of its motion (re4_objects.crank_turn), every CRANK_SAMPLE_STEP frames"""
    if "crank" not in _re4:
        import re4_enemies
        import re4_objects
        rooms = re4_objects.Rooms(re4_enemies.Packs(re4_disc()))
        _re4["crank"] = re4_objects.crank_turn(rooms.entries(re4_objects.CRANK["room"])[re4_objects.CRANK["crank_motion"]][1], CRANK_SAMPLE_STEP)
    return _re4["crank"]


def _re4_door_swing():
    if "swing" not in _re4:
        import re4_enemies
        import re4_objects
        _re4["swing"] = re4_objects.door_swing(re4_enemies.Packs(re4_disc()), DOOR_SAMPLE_STEP)
    return _re4["swing"]


def re4_disc():
    """the Resident Evil 4 disc RE4_DISC or local.json (`re4`) names"""
    iso = os.environ.get("RE4_DISC") or json.loads((ROOT / "local.json").read_text()).get("re4")
    if not iso:
        raise ValueError("no Resident Evil 4 disc: name it in local.json (\"re4\") or RE4_DISC")
    if not Path(iso).is_file():
        raise ValueError(f"the Resident Evil 4 disc {iso} isn't there")
    return iso


def re4_geometry(name, part=None):
    """the geometry of a Resident Evil 4 room object of the catalogue (re4_objects.room_geometry), read from re4_disc(); for a
    lever, `part` "handle" its handle alone or "base" the rest (each its own room object: the runtime turns the handle)"""
    if part is not None:
        if (name, part) not in _re4:
            import re4_objects
            item = _re4_item(name)
            _re4[(name, part)] = re4_objects.room_geometry(_re4["rooms"], item, re4_objects.LEVER["handle_bone"], without=part == "base")
        return _re4[(name, part)]
    if name not in _re4:
        if "rooms" not in _re4:
            import re4_enemies
            import re4_objects
            _re4["rooms"] = re4_objects.Rooms(re4_enemies.Packs(re4_disc()))
            _re4["catalog"] = {item["name"]: item for item in json.loads((GUEST / "re4_objects.json").read_text())}
        import re4_objects
        if name not in _re4["catalog"]:
            raise ValueError(f"{name}: not a Resident Evil 4 object of the catalogue")
        _re4[name] = re4_objects.room_geometry(_re4["rooms"], _re4["catalog"][name])
    return _re4[name]


_templates = {}


def scenario_templates(disc, scenario):
    """the scenario's pictures to make new ones from (outbreak_object.Templates)"""
    import outbreak_object
    if scenario not in _templates:
        for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
            try:
                members = disc.open(f"{dat}/r{scenario:03d}.afs").members()
                break
            except FileNotFoundError:
                continue
        else:
            raise FileNotFoundError(f"r{scenario:03d}.afs: not on the disc")
        _templates[scenario] = outbreak_object.Templates(members, picture_count(disc, scenario))
    return _templates[scenario]


def picture_count(disc, scenario):
    """How many pictures the scenario's pack begins with (the first word of its r<NNN>_h.bin, which then names the pack's other members in order)"""
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            head = dict(disc.open(dat).members())[f"r{scenario:03d}_h.bin"].read()
            return struct.unpack_from("<I", head, 0)[0]
        except (FileNotFoundError, KeyError):
            continue
    raise FileNotFoundError(f"r{scenario:03d}_h.bin: not on the disc")


def _pack_member(disc, scenario, index):
    """The bytes of member number `index` of the scenario's pack (a picture's .sld for the numbers below picture_count)"""
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            return disc.open(f"{dat}/r{scenario:03d}.afs").members()[index][1].read()
        except FileNotFoundError:
            continue
    raise FileNotFoundError(f"r{scenario:03d}.afs: not on the disc")


def repainted(game, scenario, edits):
    """{(pack, member): bytes} of the room pictures painted over with your images (edits["textures"]: the picture's number in the pack -> a data: URL)"""
    import base64
    import io

    from PIL import Image

    import bh_sld
    import tm2

    out = {}
    if not edits.get("textures"):
        return out
    disc = archive.Archive(game)
    pack = f"r{scenario:03d}.afs"
    members = None
    for dat in ("/NETBIO00.DAT", "/NETBIO01.DAT"):
        try:
            members = disc.open(f"{dat}/{pack}").members()
            break
        except FileNotFoundError:
            continue
    for index, url in edits["textures"].items():
        name, node = members[int(index)]
        image = Image.open(io.BytesIO(base64.b64decode(url.split(",", 1)[1])))
        out[(pack, name)] = bh_sld.pack(tm2.restyle(bh_sld.unpack(node.read()), image))
    return out


def make_handler(studio):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def send(self, code, body, kind="application/json"):
            payload = body if isinstance(body, bytes) else body.encode()
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(payload)

        def body(self):
            return json.loads(self.rfile.read(int(self.headers.get("Content-Length", 0))) or b"{}")

        def refused(self, changes=False):
            """True (and a 403 sent) for a request the page didn't make. Any web page open in the browser can send to 127.0.0.1: a form or a text/plain
            POST goes without the browser asking first, so a POST or PUT must say it is JSON (which makes the browser ask, and this server never agrees);
            and a page whose own name was pointed at 127.0.0.1 (DNS rebinding) arrives with that name as its Host, so only this server's own names are taken"""
            port = self.server.server_address[1]
            host_ok = self.headers.get("Host", "") in (f"127.0.0.1:{port}", f"localhost:{port}")
            json_ok = not changes or self.headers.get("Content-Type", "").split(";")[0].strip() == "application/json"
            if host_ok and json_ok:
                return False
            self.send(403, json.dumps({"error": "not from the Studio's own page"}))
            return True

        def do_GET(self):
            if self.refused():
                return
            url = urlparse(self.path)
            query = parse_qs(url.query)
            try:
                if url.path == "/api/scene":
                    self.send(200, json.dumps(studio.scene()))
                elif url.path == "/api/project":
                    self.send(200, json.dumps(studio.project()))
                elif url.path == "/api/model":
                    self.send(200, json.dumps(studio.model(query["file"][0], query.get("game", [None])[0], query.get("scenario", [None])[0])))
                elif url.path == "/api/levels":
                    self.send(200, json.dumps(studio.levels()))
                elif url.path == "/api/tex":
                    png = studio.texture(int(query["index"][0]), query.get("game", [None])[0], query.get("scenario", [None])[0])
                    self.send(200 if png else 404, png or b"", "image/png")
                elif url.path == "/api/status":
                    running = bool(studio.process and studio.process.poll() is None)
                    self.send(200, json.dumps({"running": running, "status": getattr(studio, "status", ""), "automatable": bh_autoplay.supported(studio.game, studio.scenario), "start_room": bh_autoplay.KNOWN.get((studio.game, studio.scenario), {}).get("start_room")}))
                elif url.path == "/api/download":
                    patch = ROOT / "work" / "studio" / f"{studio.game}-play.patch"
                    if not patch.exists():
                        self.send(404, "{}")
                    else:   # the last build, to keep: the runtime takes it with --patch
                        data = patch.read_bytes()
                        self.send_response(200)
                        self.send_header("Content-Type", "application/octet-stream")
                        self.send_header("Content-Length", str(len(data)))
                        self.send_header("Content-Disposition", f'attachment; filename="my-{studio.game}-level.patch"')
                        self.end_headers()
                        self.wfile.write(data)
                elif url.path == "/api/character":
                    self.send(200, json.dumps(studio.character(int(query["kind"][0]), int(query["cls"][0]))))
                elif url.path == "/api/characters":
                    import bh_characters
                    self.send(200, json.dumps(bh_characters.enemy_models(studio.game)))
                elif url.path == "/api/character/picture":
                    self.send(200, studio.character_picture(query["key"][0]), "image/png")
                elif url.path == "/api/re4/objects":
                    self.send(200, json.dumps(studio.re4_objects()))
                elif url.path == "/api/re4/model":
                    self.send(200, json.dumps(studio.re4_model(query["name"][0])))
                elif url.path == "/api/re4/tex":
                    self.send(200, studio.re4_texture(query["name"][0], int(query["k"][0])), "image/png")
                elif url.path == "/api/re4/weapons":
                    self.send(200, json.dumps(studio.re4_weapons()))
                elif url.path == "/api/re4/weapon/picture":
                    self.send(200, studio.re4_weapon_picture(query["item"][0]), "image/png")
                elif url.path == "/api/re4/enemies":
                    self.send(200, json.dumps(studio.re4_enemies()))
                elif url.path == "/api/re4/enemy/picture":
                    self.send(200, studio.re4_enemy_picture(query["key"][0]), "image/png")
                elif url.path == "/api/messages":
                    self.send(200, json.dumps(studio.messages()))
                elif url.path.startswith("/api/"):
                    self.send(404, "{}")
                else:
                    name = "index.html" if url.path in ("", "/") else url.path.lstrip("/")
                    target = (WEB / name).resolve()
                    if WEB.resolve() not in target.parents and target != WEB.resolve() or not target.is_file():
                        self.send(404, "not found", "text/plain")
                    else:
                        self.send(200, target.read_bytes(), TYPES.get(target.suffix, "application/octet-stream"))
            except Exception as error:  # told to the page, not a crash
                traceback.print_exc()
                self.send(500, json.dumps({"error": str(error)}))

        def do_PUT(self):
            if self.refused(changes=True):
                return
            try:
                if urlparse(self.path).path == "/api/project":
                    studio.save_project(self.body())
                    self.send(200, "{}")
                else:
                    self.send(404, "{}")
            except Exception as error:
                self.send(500, json.dumps({"error": str(error)}))

        def do_POST(self):
            if self.refused(changes=True):
                return
            path = urlparse(self.path).path
            try:
                body = self.body()
                if path == "/api/build":
                    self.send(200, json.dumps(studio.build(body.get("edits", {}), body.get("english", True))))
                elif path == "/api/play":
                    self.send(200, json.dumps(studio.play(body.get("patch"), body.get("hops"), body.get("at"))))
                elif path == "/api/stop":
                    studio.stop()
                    self.send(200, "{}")
                elif path == "/api/switch":
                    studio.switch(body["game"], int(body["scenario"]))
                    self.send(200, "{}")
                else:
                    self.send(404, "{}")
            except (SystemExit, Exception) as error:
                traceback.print_exc()
                self.send(400, json.dumps({"error": str(error)}))

    return Handler


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    port = 8770
    if "--port" in argv:
        port = int(argv[argv.index("--port") + 1])
        args = [a for a in args if a != str(port)]
    game = args[0] if args else "file2"
    scenario = int(args[1]) if len(args) > 1 else scenarios(game)[0]
    studio = Studio(game, scenario)
    server = ThreadingHTTPServer(("127.0.0.1", port), make_handler(studio))
    url = f"http://127.0.0.1:{port}/"
    print(f"Outbreak Studio: {url}   ({game} r{scenario:03d}; Ctrl+C stops)")
    if "--no-open" not in argv and sys.platform == "darwin":
        subprocess.Popen(["open", url])
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        studio.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
