"""A guest object as an object of an Outbreak room model: its geometry a new mesh on a new bone of the room's model, as the
Studio's Library objects are added (bh_model.Model.add_object), and each of its textures a new picture of the scenario's pack
(laid after the pack's own by bh_studio_build.compose, as a Library object of another scenario brings its pictures).

A picture is one of the scenario's own 4-bit square TIM2 pictures (File 1's first scenario: its 775 pictures all square, 32 to
256, all but two 4 or 8 bit) painted over with the texture (tm2.restyle: scaled to the picture's size, a palette of its own), so its
format is one the game already draws; the texture coordinates are in 0..1 across a texture and stay so on the stretched
picture. Coordinates beyond 0..1 repeat it, as the rooms' own do (File 1's bar: up to 12).
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import bh_nbd  # noqa: E402
import bh_sld  # noqa: E402
import tm2  # noqa: E402

FOUR_BIT = 4      # TIM2 image type of a 16 colour picture


class Templates:
    """the scenario's 4-bit square pictures, one of each size, found as asked for (`members` the pack's [(name, node)] and
    `count` its pictures, the first members)"""

    def __init__(self, members, count):
        self.members, self.count, self.found = members, count, {}

    def tim2(self, side):
        """a 4-bit side x side picture of the scenario, as TIM2 bytes"""
        if side not in self.found:
            for name, node in self.members[:self.count]:
                data = bh_sld.unpack(node.read())
                p = tm2.pictures(data)[0]
                if p.width == p.height == side and p.img_type == FOUR_BIT:
                    self.found[side] = data
                    break
            else:
                raise ValueError(f"the scenario has no 4-bit {side}x{side} picture to make a picture of that size from")
        return self.found[side]


def picture_side(image):
    """the side of the square picture a texture is given: its longer side, from 64 to 256 (the sizes the scenario's 4-bit
    pictures come in)"""
    longest = max(image.size)
    return next(s for s in (64, 128, 256) if s >= longest) if longest <= 256 else 256


def picture(templates, image):
    """the .sld bytes of a new picture showing `image`"""
    return bh_sld.pack(tm2.restyle(templates.tim2(picture_side(image)), image))


def add(model, like, geometry, pictures):
    """adds the guest object to `model` (a bh_model.Model): `geometry` as re4_objects.room_geometry gives it, `pictures` the
    pack's picture number of each of its textures. The new materials copy the first material of object `like` (the room's
    own). Its vertices are lit with the room's average light (room_light). Returns the new object's number; it stands plain (no scale or turn) on a
    bone of its own, at the bone it copies"""
    template = bytes(model.meshes()[like])
    like_material = first_material(template)
    nine, _ = model.materials()
    record = bytes(nine[like_material])
    materials = [model.material_for(number, record, (picture_side(image),) * 2)
                 for number, image in zip(pictures, geometry["textures"])]
    node = bh_nbd.make_mesh_node(template, geometry["positions"], geometry["uvs"], geometry["triangles"],
                                 [materials[t] for t in geometry["triangle_textures"]], room_light(model))
    return model.add_object(node, identity=True)


def room_light(model):
    """(r, g, b, 255): the average of the room's baked vertex light (each vertex's colour, 128 leaving the picture as it is), opaque (measured in the
    bar: a barrel with alpha 128 was drawn half see-through, with 255 solid, as a crate beside it was). Taken from one
    object (make_mesh_node's default, the template's own) a new object in File 1's bar copying object 0, which stands in shadow (27, 25, 20), was
    near black; the bar's average is (97, 86, 76)"""
    data = model.to_bytes()
    amo = next(c for c in bh_nbd.chunks(data) if c[0] == "AMO")
    colours = [c for mesh in bh_nbd.meshes(data, amo[1], amo[2]) for c in mesh.colours]
    if not colours:
        raise ValueError("the room's model has no vertex light to light a new object with")
    return tuple(sum(c[k] for c in colours) / len(colours) for k in range(3)) + (255.0,)


def first_material(mesh):
    """the first material (a number of the model's) a mesh node's type 5 array names"""
    at = 12
    while at + 12 <= len(mesh):
        flags, count, size = (int.from_bytes(mesh[at + 4 * k:at + 4 * k + 4], "little") for k in range(3))
        if (flags >> 16) & 0xFF == 5 and count:
            return int.from_bytes(mesh[at + 12:at + 16], "little")
        at += size
    raise ValueError("the object to copy names no material")
