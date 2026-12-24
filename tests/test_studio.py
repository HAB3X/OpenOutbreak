#!/usr/bin/env python3
"""Checks of the editor's building blocks that need no game running (they read the disc images named in local.json):

    python3 tests/test_studio.py

What is measured in the running game is in docs/research; these keep the pieces that were measured from breaking.
"""
import io
import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import bh_archive as archive  # noqa: E402
import bh_collision  # noqa: E402
import bh_nbd  # noqa: E402
import bh_rdt  # noqa: E402
import bh_sld  # noqa: E402
import tm2  # noqa: E402


def room(game, member):
    for _, name, node in bh_rdt.rooms(game):
        if name == member:
            r = bh_rdt.Room(node.read())
            r.unlimited = True          # as the builder has it when the rebuilt disc lays the grown file
            return r
    raise KeyError(member)


class Script(unittest.TestCase):
    def test_prepend_moves_the_headers_offsets(self):
        r = room("file2", "r0400300.rdt")
        before = r.script_words()
        first = r.first_instruction(0)
        r.insert_script(first, [(2 << 24) | 0x110, 7, 5, 0])
        after = r.script_words()
        self.assertEqual(len(after), len(before) + 4)
        self.assertEqual(after[9], before[9] + 16)       # thread 1 starts later by the four words
        self.assertEqual(after[8], before[8])            # thread 0 starts where it did

    def test_second_thread_insert_keeps_thread_starts(self):
        r = room("file2", "r0400300.rdt")
        before = r.script_words()
        r.insert_script(r.first_instruction(1), [(2 << 24) | 0x110, 7, 5, 0])
        after = r.script_words()
        self.assertEqual((after[8], after[9]), (before[8], before[9]))

    def test_sgl_replace_keeps_the_index_consistent(self):
        r = room("file2", "r0400300.rdt")
        words = r.script_words()
        sgl = bh_rdt.Sgl(archive.Archive("file2").open("/NETBIO00.DAT/r040.afs/r040.sgl").read())
        r.insert_script(r.first_instruction(0), [(2 << 24) | 0x110, 7, 5, 0])
        grown = bh_rdt.Sgl(sgl.replace_script(3, words, r.script_words()))
        self.assertEqual(len(grown.data), len(sgl.data) + 16)
        self.assertIsNotNone(grown.find_script(3, r.script_words()))

    def test_start_records_found_in_the_zoo(self):
        import bh_studio

        self.assertEqual(bh_studio.start_room("file2", 40), 3)


class Models(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = archive.Archive("file2").open("/NETBIO00.DAT/r040.afs/r0400300.nbd").read()

    def test_a_copied_object_parses_and_links(self):
        new, number = bh_nbd.clone_object(self.data, 84, (100, 0, 0))
        amo = next(c for c in bh_nbd.chunks(new) if c[0] == "AMO")
        self.assertEqual(len(bh_nbd.meshes(new, amo[1], amo[2])), 126)
        ahi = next(c for c in bh_nbd.chunks(new) if c[0] == "AHI")
        records = bh_nbd.bone_records(new, ahi[1], ahi[2])
        self.assertEqual(len(records), 128)
        self.assertEqual(struct.unpack_from("<i", new, records[-1] + 64)[0], number)     # the bone carries its own object number

    def test_an_object_made_from_geometry_reads_back(self):
        g = {"positions": [(0, 0, 0), (1, 0, 0), (0, 1, 0)], "uvs": [(0, 0), (1, 0), (0, 1)], "triangles": [(0, 1, 2)], "material": 3}
        new, _ = bh_nbd.clone_object(self.data, 84, None, g)
        amo = next(c for c in bh_nbd.chunks(new) if c[0] == "AMO")
        mesh = bh_nbd.meshes(new, amo[1], amo[2])[-1]
        self.assertEqual(mesh.positions, [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)])
        self.assertEqual(mesh.strips, [[0, 1, 2]])

    def test_an_object_of_another_room_comes_in_with_its_pictures(self):
        import bh_model
        disc = archive.Archive("file2")
        src = bh_model.Model(disc.open("/NETBIO00.DAT/r040.afs/r0400400.nbd").read())
        dst = bh_model.Model(self.data)
        before = len(dst.meshes())
        number = dst.import_object(src, 94)
        self.assertEqual(number, before)
        again = bh_model.Model(dst.to_bytes())
        self.assertEqual(len(again.meshes()), before + 1)

    def test_an_object_of_another_scenario_brings_its_pictures(self):
        import bh_model
        import bh_studio
        edits = {"rooms": {"r0010100.rdt": {"new_objects": [{"library": {"room": "r0418000.rdt", "mesh": 10, "game": "file1", "scenario": 41}}]}}}
        models, pictures = bh_studio.grown_models("file1", 1, edits)
        source = bh_model.Model(bh_studio._room_model(archive.Archive("file1"), 41, "r0418000.nbd"))
        wanted = list(dict.fromkeys(source.mesh_pictures(10)))
        self.assertEqual(len(pictures), len(wanted))
        self.assertEqual(pictures[0], bh_studio._pack_member(archive.Archive("file1"), 41, wanted[0]))
        bar = bh_model.Model(models[("r001.afs", "r0010100.nbd")])
        own = bh_studio.picture_count(archive.Archive("file1"), 1)
        self.assertEqual(sorted(set(bar.mesh_pictures(len(bar.meshes()) - 1))), list(range(own, own + len(wanted))))

    def test_the_model_says_how_many_objects_and_bones_it_has(self):
        import bh_rdt_edit
        model = bh_rdt_edit.model_json("file1", 1, "r0010100.nbd")
        # a copy put in the bar is object 96 on bone 99 (the builder appends both): the page numbered it bone - 2 = 97, which no object is
        self.assertEqual(model["objects"], 96)
        self.assertEqual(len(model["bones"]), 99)

    def test_a_material_names_its_texture_by_its_last_word(self):
        import bh_model
        bar = bh_model.Model(archive.Archive("file1").open("/NETBIO00.DAT/r001.afs/r0010100.nbd").read())
        # measured in the game (the bar, File 1): object 19, the floor, is dark wood planks (picture 3); object 43, the counter's top, dark carved wood (picture 4)
        self.assertEqual(bar.picture_of(39), 3)
        self.assertEqual(bar.picture_of(10), 4)

    def test_an_object_stands_on_the_bone_that_names_it(self):
        data = archive.Archive("file1").open("/NETBIO00.DAT/r001.afs/r0010100.nbd").read()
        ahi = next(c for c in bh_nbd.chunks(data) if c[0] == "AHI")
        carriers = bh_nbd.mesh_bones(data, ahi[1], ahi[2])
        # the bar's bottle shelves (objects 54-58): the game's own GS recording from camera 6 draws all 396 of their triangles ahead of the camera, where these bones put them
        # (bone i + 2 put them behind it)
        self.assertEqual(carriers[57], 95)
        self.assertEqual(carriers[63], 52)
        self.assertEqual(sorted(carriers), list(range(96)))
        self.assertEqual(len(set(carriers.values())), 96)

    def test_a_moved_object_changes_the_bone_that_carries_it(self):
        import bh_studio
        change = {"offset": [1.0, 2.0, 3.0]}
        built = bh_studio.scenery_as_models("file1", 1, {"rooms": {"r0010100.rdt": {"scenery": {"57": change}}}})
        self.assertEqual(built["models"]["r0010100.nbd"]["bones"], {"95": change})


    def test_a_mesh_says_when_it_adds_light(self):
        import bh_rdt_edit
        meshes = {m["mesh"]: m for m in bh_rdt_edit.model_json("file1", 1, "r0010100.nbd")["meshes"]}
        # the game's GS recording of the bar from camera 6 draws object 80 (128 triangles, the street's reflection on the window) additively and the
        # canopy (64) normally: the RenderAttribs' alpha destination word (12) is 1 for the one, 3 for the other
        self.assertTrue(meshes[80]["additive"])
        self.assertFalse(meshes[64]["additive"])


class Characters(unittest.TestCase):
    def test_an_enemy_is_drawn_with_its_own_model(self):
        import io

        import bh_characters
        from PIL import Image
        self.assertEqual(bh_characters.model_file("file1", 1, 9), "E01_09.NBD")
        self.assertIsNone(bh_characters.model_file("file1", 1, 85))        # no E01_85.NBD: Studio draws a figure for it and says why
        model = bh_characters.character_json("file1", "E01_09.NBD")
        self.assertEqual(model["tids"], ["E01_09.NBD#0"])
        self.assertEqual(len(model["meshes"]), 1)
        picture = Image.open(io.BytesIO(bh_characters.picture_png("file1", "E01_09.NBD#0")))
        self.assertEqual(picture.size, (256, 256))


class Enemies(unittest.TestCase):
    def test_a_new_file1_enemy_takes_its_copys_difficulty(self):
        import bh_enemies
        enemies = bh_enemies.Enemies("file1", 1)
        spec = {"room": 1, "variant": 0, "position": [8820, 0, 12620], "facing": 0, "id": 1, "class": 30, "modes": 15, "hp_tier": 3, "like": 18}
        out = bh_enemies.grown(enemies, [spec])
        # File 1 keeps a copy of a room's group for each difficulty, byte 30 of each record the copy's number (the bar's zombie: 0, 1, 2, 3 in its four copies;
        # the game made the bar's enemies of copy 1 and none of three new ones written with 15)
        found = sorted(r[30] for _, r in bh_enemies._records(out["sgl_e001.emd"]) if struct.unpack_from("<3i", r, 16) == (8820, 0, 12620))
        self.assertEqual(found, [0, 1, 2, 3])


    def test_a_new_enemy_of_another_kind_takes_that_kinds_own_record(self):
        import bh_enemies
        enemies = bh_enemies.Enemies("file1", 1)
        spec = {"room": 3, "variant": 0, "position": [9560, 0, 13330], "facing": 0, "id": 6, "class": 0, "modes": 15, "hp_tier": 3, "like": 18}
        out = bh_enemies.grown(enemies, [spec])
        made = [r for _, r in bh_enemies._records(out["sgl_e001.emd"]) if struct.unpack_from("<3i", r, 16) == (9560, 0, 13330)]
        self.assertEqual(len(made), 4)
        room = [r for _, r in bh_enemies._records(out["sgl_e001.emd"]) if r[28] == 3 and r[2] == 59][0]     # room 3's own enemy
        kind = bh_enemies.kind_record("file1", 6, 0)
        for r in made:
            # measured in room 3 (File 1): a kind 6 enemy made this way was created, came after the party and raised the virus gauge; with
            # a zombie's record it crashed, with its own whole record (word 8 and 18 of its scenario) it wasn't created
            self.assertEqual(r[2], 6)
            self.assertEqual(r[32], kind[32])
            self.assertEqual(r[33:36], room[33:36])
            self.assertEqual(r[72:76], room[72:76])
            self.assertEqual(r[40:51] + r[52:68], kind[40:51] + kind[52:68])      # (byte 51 is the hit-point tier the spec sets)


    def test_only_kinds_the_game_has_ai_for_are_placeable(self):
        import bh_enemies
        import bh_archive as arc
        game = arc.Archive("file1").open("/PROG/GAME.BIN").read()
        routine = struct.unpack_from("<70h", game, 0x6D7040 - 0x540000)
        # File 1's kind-to-AI map gives a routine to exactly the kinds its scenarios have; the rest get 0, a stand-in
        self.assertEqual(sorted(bh_enemies.kinds_of("file1")), sorted(k for k in range(70) if routine[k]))


class Voices(unittest.TestCase):
    def test_an_adx_written_is_one_the_game_reads_as_its_own(self):
        # Kevin's "Hey there!" (File 1's vo00100.afs, 25) read and written again: the same size and header as the game's, and
        # within ADX's own error (its 4 bit steps)
        import bh_adx
        import numpy as np

        voices = dict(archive.Archive("file1").open("/NETBIO01.DAT").members())["adxsnd.afs"]
        clip = dict(voices.members())["vo00100.afs"].members()[25][1].read()
        rate, pcm = bh_adx.decode(clip)
        again = bh_adx.encode(pcm[0], rate)
        self.assertEqual((len(again), again[:bh_adx.HEAD]), (len(clip), clip[:bh_adx.HEAD]))
        heard = bh_adx.decode(again)[1][0].astype(float)
        noise = ((heard - pcm[0]) ** 2).sum()
        self.assertGreater(10 * np.log10((pcm[0].astype(float) ** 2).sum() / noise), 30)

    def test_a_member_added_to_an_archive_without_names(self):
        # NETBIO01.DAT's pl00_vo.afs has no name table: a member goes after its last, the rest where they were
        import bh_vdisc

        disc = bh_vdisc.VDisc("file1")
        inner = disc.open("/NETBIO01.DAT").member("pl00_vo.afs")
        count, entries, _, _, _ = inner.afs()
        before = inner.read(entries[25][0], 64)
        inner.add_member(f"m{count:04d}", b"new" * 100)
        count2, entries2, name_at, _, names = inner.afs()
        self.assertEqual((count2, names[-1], name_at), (count + 1, f"m{count:04d}", 0))
        self.assertEqual(inner.read(entries2[-1][0], 3), b"new")
        self.assertEqual(inner.read(entries2[25][0], 64), before)
        with self.assertRaises(ValueError):
            inner.add_member("m0000", b"x")


class Pictures(unittest.TestCase):
    def test_restyle_round_trips_through_the_game_codec(self):
        from PIL import Image

        member = archive.Archive("file2").open("/NETBIO00.DAT/r040.afs").members()[10][1]
        raw = bh_sld.unpack(member.read())
        picture = tm2.pictures(raw)[0]
        image = Image.new("RGBA", (picture.width, picture.height), (200, 30, 30, 255))
        new = tm2.restyle(raw, image)
        self.assertEqual(len(new), len(raw))
        self.assertEqual(bh_sld.unpack(bh_sld.pack(new)), new)
        self.assertEqual(tm2.pictures(new)[0].image().getpixel((3, 3))[0] > 150, True)


    def test_palette_alpha_is_read_as_the_game_keeps_it(self):
        # this game's palettes keep 255 as opaque (tm2.restyle), so 130 is half see-through: File 1's character select's
        # figure strip (select.tex picture 6) holds 0 to 255; read doubled, 130 was taken for opaque and a figure encoded
        # with it was drawn half see-through
        import bh_pictures

        offset, raw, stream, packed = bh_pictures.Container(archive.Archive("file1"), "romdata.afs/select.tex").blob(0)
        strip = tm2.files(stream)[6][1][0]
        stored = sorted({strip.data[strip.clut_at + i * 4 + 3] for i in range(256)})
        self.assertEqual(sorted({a for _, _, _, a in strip.palette()}), stored)
        self.assertGreater(stored[-2], 128)


    def test_a_24_bit_picture_decodes(self):
        # File 1's r001_d50.sld (texture 383) is a 64 x 64 picture of three bytes a pixel (TIM2 image type 2): the 3D view asked for it and got an error
        member = dict(archive.Archive("file1").open("/NETBIO00.DAT/r001.afs").members())["r001_d50.sld"]
        picture = tm2.pictures(bh_sld.unpack(member.read()))[0]
        self.assertEqual(picture.img_type, 2)
        image = picture.image()
        self.assertEqual(image.size, (64, 64))
        self.assertEqual(image.getpixel((5, 5))[3], 255)


class Collision(unittest.TestCase):
    def test_the_ground_file_round_trips_and_a_floor_box_cuts_it(self):
        node = dict(archive.Archive("file2").open("/NETBIO00.DAT/r040.afs").members())["g0400300.bin"]
        ground = bh_collision.Collision(node.read())
        count = len(ground.triangles)
        self.assertGreater(count, 0)
        cut = [piece for t in ground.triangles for piece in bh_collision.without_box(t, {"min": [11700, 10900], "max": [12200, 11400]})]
        self.assertGreaterEqual(len(cut), count)
        ground.triangles = cut + bh_collision.floor_triangles({"min": [11700, 10900], "max": [12200, 11400], "y": -60})
        again = bh_collision.Collision(ground.tobytes())
        self.assertEqual(len(again.triangles), len(ground.triangles))


class Rooms(unittest.TestCase):
    def test_every_room_of_both_games_still_checks_out(self):
        for game in ("file1", "file2"):
            bad = []
            for pack, name, node in bh_rdt.rooms(game):
                try:
                    problems = bh_rdt.Room(node.read()).check()
                except Exception as error:      # a room the reader can't take
                    problems = [str(error)]
                if problems:
                    bad.append((pack, name, problems[:1]))
            self.assertLess(len(bad), 5, bad[:3])

    def test_scripts_hide_objects_by_the_table(self):
        self.assertTrue(room("file1", "r0010200.rdt").initially_hidden())


class GuestCharacter(unittest.TestCase):
    """tools/guest/outbreak_character.py, on Kevin's costume (File 1's P00_00.nbd)"""

    @classmethod
    def setUpClass(cls):
        sys.path.insert(0, str(ROOT / "tools" / "guest"))
        import outbreak_character
        cls.oc = outbreak_character
        cls.kevin = archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs/P00_00.nbd").read()
        chunks = {c[0]: c for c in bh_nbd.chunks(cls.kevin)}
        _, at, size, _ = chunks["AMO"]
        model = cls.oc._nodes(cls.kevin, at, at + size)[0]
        meshes = next(n for n in cls.oc._nodes(cls.kevin, model[2] + 12, model[3]) if n[0] == 2)
        cls.body = cls.oc._nodes(cls.kevin, meshes[2] + 12, meshes[3])[0]

    def arrays(self, data, start, end):
        """{type: (count, payload)} of a mesh node's arrays, the strips' under ("strips", type)"""
        out = {}
        for flags, count, at, stop in self.oc._nodes(data, start + 12, end):
            if (flags >> 16) & 0xFF == 0:
                for f, c, a, e in self.oc._nodes(data, at + 12, stop):
                    out[("strips", (f >> 16) & 0xFF)] = (c, data[a + 12:e])
            else:
                out[(flags >> 16) & 0xFF] = (count, data[at + 12:stop])
        return out

    def body_data(self):
        a = self.arrays(self.kevin, self.body[2], self.body[3])
        n = a[7][0]
        floats = lambda kind, width: [struct.unpack_from(f"<{width}f", a[kind][1], 4 * width * i) for i in range(n)]
        strips = []
        for kind in (3, 4):
            count, payload = a[("strips", kind)]
            at = 0
            for _ in range(count):
                k = struct.unpack_from("<I", payload, at)[0]
                strips.append(list(struct.unpack_from(f"<{k}I", payload, at + 4)))
                at += 4 + 4 * k
        materials = struct.unpack_from(f"<{a[5][0]}I", a[5][1])
        strip_materials = [materials[m] for m in struct.unpack_from(f"<{a[6][0]}I", a[6][1])]
        palette = struct.unpack_from(f"<{a[16][0]}I", a[16][1])
        weights, at = [], 0
        for _ in range(n):
            k = struct.unpack_from("<I", a[12][1], at)[0]
            weights.append([(palette[b], w) for b, w in (struct.unpack_from("<If", a[12][1], at + 4 + 8 * j) for j in range(k))])
            at += 4 + 8 * k
        return floats(7, 3), floats(8, 3), floats(10, 2), list(zip(strip_materials, strips)), weights

    def test_the_writer_makes_kevins_body_as_his_file_has_it(self):
        positions, normals, uvs, strips, weights = self.body_data()
        mine = self.oc._mesh(positions, normals, uvs, strips, weights)
        self.assertEqual(mine, self.kevin[self.body[2]:self.body[3]])

    def test_a_built_costume_keeps_the_templates_meshes_and_types_its_strips_by_bones(self):
        from PIL import Image
        positions, normals, uvs, strips, _ = self.body_data()
        parts = [(positions, normals, uvs, [s for m, s in strips if m == material], Image.new("RGBA", (256, 256)), None)
                 for material in (0, 1)]
        built = self.oc.build(self.kevin, parts)
        self.assertLessEqual(len(built), len(self.kevin))
        chunks = {c[0]: c for c in bh_nbd.chunks(built)}
        _, at, size, _ = chunks["AMO"]
        model = self.oc._nodes(built, at, at + size)[0]
        meshes = next(n for n in self.oc._nodes(built, model[2] + 12, model[3]) if n[0] == 2)
        nodes = self.oc._nodes(built, meshes[2] + 12, meshes[3])
        self.assertEqual(len(nodes), 4)                  # Kevin's four places, the guest in the first
        # only bones Kevin's own vertices hang on (not his neck, bone 20, nor his nodes 0, 1, 2 and 22)
        self.assertLessEqual(self.oc._weighted_bones(built), self.oc._weighted_bones(self.kevin))
        self.assertNotIn(20, self.oc._weighted_bones(self.kevin))
        a = self.arrays(built, nodes[0][2], nodes[0][3])
        self.assertEqual(a[7][0], len(set(zip(positions, normals, uvs))))     # a vertex given in both parts is one
        self.assertEqual(struct.unpack_from(f"<{a[5][0]}I", a[5][1]), (0, 1))
        bones, at = [], 0                                # each vertex's bones
        for _ in range(a[12][0]):
            k = struct.unpack_from("<I", a[12][1], at)[0]
            bones.append(tuple(struct.unpack_from("<I", a[12][1], at + 4 + 8 * j)[0] for j in range(k)))
            at += 4 + 8 * k
        count, payload = a[("strips", 3)]
        at = 0
        for _ in range(count):
            k = struct.unpack_from("<I", payload, at)[0]
            vertices = struct.unpack_from(f"<{k}I", payload, at + 4)
            self.assertEqual(len({bones[v] for v in vertices}), 1)      # type 3: one and the same bone
            self.assertEqual(len(bones[vertices[0]]), 1)
            at += 4 + 4 * k


class Motions(unittest.TestCase):
    def test_every_motion_bank_reads(self):
        import re

        import bh_motion
        for game in ("file1", "file2"):
            for name, node in archive.Archive(game).open("/NETBIO00.DAT/romdata.afs").members():
                if re.match(r"(?i)^[a-z]+\d*_tbl\.bin$", name):
                    bh_motion.bank(node.read())            # raises on anything not as the reader has it

    def test_the_zombies_bank_has_its_tables_and_a_lower_and_upper_body_pair(self):
        import bh_motion
        data = next(n for name, n in archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs").members()
                    if name == "e01_tbl.bin").read()
        self.assertEqual([count for _, count in bh_motion.tables(data)], [2, 120, 20, 100, 120, 40, 0, 0])
        lower, upper = (m for t, i, m in bh_motion.bank(data) if t == 1 and i < 2)   # list 0: both -1
        self.assertEqual((len(lower.tracks), len(upper.tracks)), (10, 12))
        self.assertAlmostEqual(lower.pose(0)[2]["place"][1], 1729 / 16)     # the root at his hips' height

    def test_a_bank_rebuilt_unchanged_is_its_own_bytes_and_a_replaced_motion_lands(self):
        import bh_motion
        data = next(n for name, n in archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs").members()
                    if name == "pl00_pc_000.bin").read()           # 20 KB after its motions, kept where it is
        self.assertEqual(bh_motion.rebuilt(data, {}), data)
        first = min(m.at for _, _, m in bh_motion.bank(data))
        still = bh_motion.Motion.made([[bh_motion.Channel.made(8, [(0.5, 0, 0, 0), (0.5, 10, 0, 0)])]])
        out = bh_motion.rebuilt(data, {first: still})
        self.assertEqual(len(out), len(data))
        moved = [m for _, _, m in bh_motion.bank(out) if len(m.tracks) == 1 and m.tracks[0][0].keys[0][0] == 0.5]
        self.assertTrue(moved)

    def test_a_whole_number_turn_is_a_16384th_of_a_turn(self):
        # In the bar, Kevin's upper arms turned by 4096 hang straight down from his T-pose rest: a quarter turn
        import math

        import bh_motion
        self.assertEqual(bh_motion.Channel.made11(32, [(-math.pi / 2, 0)]).keys[0][0], -4096)
        # and standing (motion 100's upper body, his bank's first pair) his collarbone and upper arm (nodes 12, 13)
        # take the arm down most of a quarter turn, not a sixth of one
        data = next(n for name, n in archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs").members()
                    if name == "pl00_pc_000.bin").read()
        upper = next(m for t, i, m in bh_motion.bank(data) if t == 1 and i == 1)
        down = sum(c.at(0) for node in (2, 3) for c in upper.tracks[node] if c.bit == 32)
        self.assertLess(down, -math.radians(70))

    def test_motions_encode_back_to_their_own_bytes(self):
        import bh_motion
        data = next(n for name, n in archive.Archive("file1").open("/NETBIO00.DAT/romdata.afs").members()
                    if name == "e01_tbl.bin").read()
        for _, _, m in bh_motion.bank(data):
            self.assertEqual(m.encode(), data[m.at:m.at + m.size])



class GroundBoxes(unittest.TestCase):
    """The Floor tool's boxes: the edits give the height people stand at, the build writes each game's ground file's y (File 1
    its own: Kevin stood at 100 on a box of height 100 in the bar; File 2 negated: its room 3)"""

    BOX = {"min": [8096, 12856], "max": [8696, 13456]}

    def ground(self, game, room, box):
        import bh_room_patch

        replacements = {}
        bh_room_patch.build(game, {"rooms": {room: {"collision": {"ground_boxes": [box]}}}}, replacements)
        (data,) = replacements.values()
        return bh_collision.Collision(data)

    def test_file1_stands_at_the_triangles_y(self):
        ground = self.ground("file1", "r0010100.rdt", {**self.BOX, "height": 100})
        inside = [t for t in ground.triangles if all(8096 <= p[0] <= 8696 and 12856 <= p[2] <= 13456 for p in t.p)]
        self.assertTrue(inside)
        self.assertTrue(all(p[1] == 100 for t in inside for p in t.p))

    def test_file2_is_as_it_was(self):
        # a height of 60 writes what the Studio wrote before heights (its y, -60), byte for byte
        box = {"min": [11000, 11000], "max": [11600, 11600]}
        new = self.ground("file2", "r0400300.rdt", {**box, "height": 60})
        old = self.ground("file2", "r0400300.rdt", {**box, "y": -60})
        self.assertEqual(new.tobytes(), old.tobytes())



class EnemyBrains(unittest.TestCase):
    """The Studio's bodies and brains (tools/bh_enemy_brains.py): each different choice a class of its own, no game placement's"""

    EDITS = {"rooms": {"r0010100.rdt": {
        "enemies": {"8": {"body": "em10:0"}, "18": {"brain": "ganado"}, "38": {"brain": "ganado"}, "28": {"body": "own"}},
        "new_enemies": [{"id": 1, "class": 9, "position": [8400, 0, 13000], "body": "salvador", "brain": "outbreak",
                         "deaths": "outbreak"}]}}}

    def test_without_an_re4_disc_nothing_changes_and_it_says_so(self):
        import bh_enemy_brains

        def none():
            raise ValueError("no Resident Evil 4 disc")
        edits, members, report = bh_enemy_brains.made("file1", 1, self.EDITS, none)
        self.assertEqual(members, {})
        self.assertIn("no Resident Evil 4 disc", report[0])
        enemies = edits["rooms"]["r0010100.rdt"]["enemies"]
        self.assertFalse(any(k in change for change in enemies.values() for k in bh_enemy_brains.KEYS))
        self.assertNotIn("class", enemies["8"])

    def test_each_choice_a_free_class_and_its_brain(self):
        import os
        import tempfile

        import bh_enemy_brains
        import bh_enemies
        import bh_studio

        try:
            bh_studio.re4_disc()
        except ValueError as missing:          # (this check reads the player's own Resident Evil 4 disc)
            self.skipTest(str(missing))
        with tempfile.TemporaryDirectory() as folder:
            os.environ["BH_RE4_PACK"] = folder
            try:
                edits, members, report = bh_enemy_brains.made("file1", 1, self.EDITS, bh_studio.re4_disc)
            finally:
                del os.environ["BH_RE4_PACK"]
            # brains.txt at the pack's top (it names each class's module: src/re4_enemy_packs.h), em10's pack in em10/
            brains = (Path(folder) / "brains.txt").read_text()
            self.assertTrue((Path(folder) / "em10" / "bones.txt").exists())
        room = edits["rooms"]["r0010100.rdt"]
        # the two enemies given the Ganado's brain on their own body (class 9 both) share a class; "own" alone is the game's own
        self.assertEqual(room["enemies"]["18"]["class"], room["enemies"]["38"]["class"])
        self.assertNotIn("class", room["enemies"]["28"])
        classes = {room["enemies"]["8"]["class"], room["enemies"]["18"]["class"], room["new_enemies"][0]["class"]}
        self.assertEqual(len(classes), 3)
        used = {e.kind for s in bh_studio.scenarios("file1") for e in bh_enemies.Enemies("file1", s).enemies if e.id == 1}
        self.assertFalse(classes & used)
        self.assertEqual(set(members), {("romdata.afs", f"E01_{c:02d}.NBD") for c in classes})
        lines = dict(line.split(" ", 1) for line in brains.splitlines())
        self.assertEqual(lines[str(room["enemies"]["8"]["class"])], "ganado")
        # Dr Salvador's class holds his chainsaw, as weapon.txt writes it; the villager's holds nothing
        import re4_as_enemy
        import re4_costumes
        self.assertEqual(lines[str(room["new_enemies"][0]["class"])],
                         "outbreak no-re4-deaths weapon " + re4_as_enemy.weapon_words(re4_costumes.WEAPONS["chainsaw"]))

    def test_only_zombies_take_them(self):
        import bh_enemy_brains
        import bh_studio

        edits = {"rooms": {"r0010100.rdt": {"new_enemies": [{"id": 36, "class": 0, "position": [0, 0, 0], "brain": "ganado"}]}}}
        with self.assertRaises(ValueError):
            bh_enemy_brains.made("file1", 1, edits, bh_studio.re4_disc)


if __name__ == "__main__":
    unittest.main(verbosity=2)
