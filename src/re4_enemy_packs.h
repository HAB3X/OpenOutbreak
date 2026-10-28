// The RE4 enemies' packs (src/re4_enemies.h): a folder a module in the RE4 pack (Re4Pack::Folder()/emNN, written by
// tools/guest/re4_as_enemy.py) with the module's skeleton, its model's nodes and its motions, loaded on first use; and the
// Studio build's choice of brain for each enemy class (brains.txt)
#pragma once

#include "re4_ganado.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Re4Enemies
{
// A module's pack: its RE4 skeleton, the bone each of its model's nodes is (and the node's parent: nodes.txt, -1 none, -2 the
// hips' place, -3 the weapon in hand; a third word, the set the node's bone is a copy in: Enemy::SetShown), its motions and
// sequences by their number in the module's archive (the decomp's: the PS2 entry + 4)
struct Pack
{
    std::string module;
    std::filesystem::path folder;
    std::vector<re4::Bone> bones;
    std::vector<int> flip;     // each bone's partner on the other side (-1 itself), for mirrored motions
    std::vector<int> nodeBone, nodeParent;
    std::vector<int> nodeSet;  // 0, or the set of a model of the body its brain swaps (em23's wings)
    re4::GanadoWeapon weapon;  // weapon.txt (em10's): what an RE4 body of a class brains.txt leaves out holds
    // objects.txt and object_ENTRY.txt: the object models its brain hangs on its body for the runtime to draw (tools/guest/
    // re4_as_enemy.py's DRAWN_OBJECTS), each its model in objects.efm and its skeleton, by its PS2 entry
    struct DrawnObject
    {
        int model = 0;
        std::vector<re4::Bone> bones;
    };
    std::map<int, DrawnObject> objects;
    // its motion and sequence `number` (null, logged once, when the pack has none)
    const re4::Motion* MotionOf(int number);
    const re4::Sequence* SequenceOf(int number);

private:
    std::map<int, std::unique_ptr<re4::Motion>> m_motions;
    std::map<int, std::unique_ptr<re4::Sequence>> m_sequences;
};

// The pack of `module` ("em10"), loaded on first use; null (logged once) when there's no RE4 pack or it has no such module
Pack* PackOf(const std::string& module);
// Whether any module's pack has been loaded
bool AnyPack();

// brains.txt (the Studio's build: Re4Pack::Folder()/brains.txt, or em10/brains.txt as builds before modules wrote it): a line a
// class, "CLASS BRAIN [no-re4-deaths] [weapon ...] [parasite MODULE] [set N] [flag N] [item ID COUNT] [type N]". BRAIN is "outbreak" (Outbreak's own; an RE4 body is
// em10's), "ganado" (em10's Ganado) or a module ("em25": its brain on its body); "no-re4-deaths" for Outbreak's brain: it dies
// as Outbreak's zombie does; "weapon" what its em10 body holds, as weapon.txt writes it; "parasite em25" a Ganado carrying a
// Plaga (em->flag 0x100000: a killing hit may bring it out of its neck)
struct ClassChoice
{
    bool re4Brain = false;     // the module's brain, not Outbreak's
    std::string module = "em10";
    bool re4Deaths = true;
    re4::GanadoWeapon weapon;
    std::string parasite;      // the module of the parasite it carries ("em25"), none when empty
    int set = 0;               // RE4's placement's set and flag for its brain (cEm::set, cEm::flag: "set N", "flag N")
    std::uint32_t flag = 0;
    int item = -1, itemCount = 0;  // the RE4 item it drops ("item ID COUNT": cEm::setItem's), -1 none
    int type = 0;              // its body's type for its brain (cModel::type: "type N"; em2d's 4 the flyer)
};
// The class's choice; null when brains.txt names it not
const ClassChoice* ChoiceOf(int cls);
}  // namespace Re4Enemies
