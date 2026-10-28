// The RE4 enemies' packs (re4_enemy_packs.h)
#include "re4_enemy_packs.h"

#include "re4_pack.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace Re4Enemies
{
namespace
{
// A weapon as weapon.txt and brains.txt write it: its type (em10's Wep_type), its hand bone, its offset and its turn
std::istream& operator>>(std::istream& in, re4::GanadoWeapon& weapon)
{
    return in >> weapon.type >> weapon.bone >> weapon.offset[0] >> weapon.offset[1] >> weapon.offset[2] >> weapon.turn[0] >>
           weapon.turn[1] >> weapon.turn[2];
}

// Each bone's partner on the other side of the body: the bone whose bind place is its own mirrored in x
std::vector<int> FlipTable(const std::vector<re4::Bone>& bones)
{
    size_t count = bones.size();
    std::vector<re4::Vec3> bind(count, re4::Vec3{});
    for (size_t i = 0; i < count; i++)
    {
        for (int b = static_cast<int>(i); b >= 0; b = bones[static_cast<size_t>(b)].parent)
        {
            for (int k = 0; k < 3; k++)
            {
                bind[i][k] += bones[static_cast<size_t>(b)].rest[k];
            }
        }
    }
    std::vector<int> flip(count, -1);
    for (size_t i = 0; i < count; i++)
    {
        if (std::fabs(bind[i][0]) < 1.0f)
        {
            continue;
        }
        for (size_t j = 0; j < count; j++)
        {
            if (j != i && std::fabs(bind[j][0] + bind[i][0]) < 1.0f && std::fabs(bind[j][1] - bind[i][1]) < 1.0f &&
                std::fabs(bind[j][2] - bind[i][2]) < 1.0f)
            {
                flip[i] = static_cast<int>(j);
            }
        }
    }
    return flip;
}

std::map<std::string, std::unique_ptr<Pack>> g_packs;   // by module; null for one looked for and missing

std::unique_ptr<Pack> Load(const std::string& module)
{
    if (Re4Pack::Folder().empty())
    {
        return nullptr;
    }
    auto pack = std::make_unique<Pack>();
    pack->module = module;
    pack->folder = Re4Pack::Folder() / module;
    std::string folder = pack->folder.string();
    std::ifstream bones(pack->folder / "bones.txt"), nodes(pack->folder / "nodes.txt");
    re4::Bone b;
    while (bones >> b.parent >> b.rest[0] >> b.rest[1] >> b.rest[2])
    {
        pack->bones.push_back(b);
    }
    for (std::string line; std::getline(nodes, line);)
    {
        std::istringstream words(line);
        int bone = 0, parent = 0, set = 0;
        if (!(words >> bone >> parent))
        {
            continue;
        }
        words >> set;
        pack->nodeBone.push_back(bone);
        pack->nodeParent.push_back(parent);
        pack->nodeSet.push_back(set);
    }
    if (pack->bones.empty() || pack->nodeBone.empty())
    {
        fprintf(stderr, "re4 enemies: %s has no bones.txt or nodes.txt (tools/guest/re4_as_enemy.py writes them)\n", folder.c_str());
        return nullptr;
    }
    pack->flip = FlipTable(pack->bones);
    std::ifstream weapon(pack->folder / "weapon.txt");
    weapon >> pack->weapon;
    std::ifstream objects(pack->folder / "objects.txt");
    for (int entry = 0, model = 0; objects >> entry >> model;)
    {
        Pack::DrawnObject& object = pack->objects[entry];
        object.model = model;
        std::ifstream bones(pack->folder / ("object_" + std::to_string(entry) + ".txt"));
        for (re4::Bone ob; bones >> ob.parent >> ob.rest[0] >> ob.rest[1] >> ob.rest[2];)
        {
            object.bones.push_back(ob);
        }
    }
    fprintf(stderr, "re4 enemies: %zu bones, %zu nodes from %s\n", pack->bones.size(), pack->nodeBone.size(), folder.c_str());
    return pack;
}

std::vector<std::uint8_t> ReadEntry(const Pack& pack, int number, const char* extension)
{
    char name[24];
    snprintf(name, sizeof(name), "%03d.%s", number - 4, extension);
    std::ifstream in(pack.folder / "motions" / name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

template <typename T>
const T* Parsed(const Pack& pack, std::map<int, std::unique_ptr<T>>& slots, int number, const char* extension, const char* what)
{
    auto& slot = slots[number];
    if (slot == nullptr)
    {
        auto bytes = ReadEntry(pack, number, extension);
        auto parsed = std::make_unique<T>();
        std::string error;
        if (bytes.empty() || !parsed->Parse(bytes, error))
        {
            fprintf(stderr, "re4 enemies: %s %s %#x: %s\n", pack.module.c_str(), what, number, bytes.empty() ? "not in the pack" : error.c_str());
            return nullptr;
        }
        slot = std::move(parsed);
    }
    return slot.get();
}

bool g_choicesRead = false;
std::map<int, ClassChoice> g_choices;

void ReadChoices()
{
    g_choicesRead = true;
    if (Re4Pack::Folder().empty())
    {
        return;
    }
    std::ifstream brains(Re4Pack::Folder() / "brains.txt");
    if (!brains)
    {
        brains.open(Re4Pack::Folder() / "em10" / "brains.txt");
    }
    std::string line;
    while (std::getline(brains, line))
    {
        std::istringstream words(line);
        int cls;
        std::string brain;
        if (!(words >> cls >> brain))
        {
            continue;
        }
        ClassChoice choice;
        // a module: an enemy's (emNN) or an RE4 room object's made an enemy (etNN: a box)
        bool module = brain.size() == 4 && (brain.rfind("em", 0) == 0 || brain.rfind("et", 0) == 0);
        if (brain != "ganado" && brain != "outbreak" && !module)
        {
            fprintf(stderr, "re4 enemies: brains.txt: class %d: \"%s\" is not a brain, line left out\n", cls, brain.c_str());
            continue;
        }
        choice.re4Brain = brain != "outbreak";
        choice.module = module ? brain : "em10";
        bool ok = true;
        std::string word;
        while (ok && words >> word)
        {
            if (word == "no-re4-deaths")
            {
                choice.re4Deaths = false;
            }
            else if (word == "parasite")
            {
                ok = static_cast<bool>(words >> choice.parasite);
                if (!ok)
                {
                    fprintf(stderr, "re4 enemies: brains.txt: class %d: \"parasite\" names no module, line left out\n", cls);
                }
            }
            else if (word == "item")
            {
                ok = static_cast<bool>(words >> choice.item >> choice.itemCount);
                if (!ok)
                {
                    fprintf(stderr, "re4 enemies: brains.txt: class %d: \"item\" names no item and count, line left out\n", cls);
                }
            }
            else if (word == "type")
            {
                ok = static_cast<bool>(words >> choice.type);
                if (!ok)
                {
                    fprintf(stderr, "re4 enemies: brains.txt: class %d: \"type\" names no number, line left out\n", cls);
                }
            }
            else if (word == "set" || word == "flag")
            {
                ok = static_cast<bool>(word == "set" ? words >> choice.set : words >> choice.flag);
                if (!ok)
                {
                    fprintf(stderr, "re4 enemies: brains.txt: class %d: \"%s\" names no number, line left out\n", cls, word.c_str());
                }
            }
            else if (word != "weapon" || !(words >> choice.weapon))
            {
                fprintf(stderr, "re4 enemies: brains.txt: class %d: \"%s\" is not a choice, line left out\n", cls, word.c_str());
                ok = false;
            }
        }
        if (ok)
        {
            g_choices[cls] = choice;
        }
    }
}
}  // namespace

const re4::Motion* Pack::MotionOf(int number) { return Parsed(*this, m_motions, number, "fcv", "motion"); }
const re4::Sequence* Pack::SequenceOf(int number) { return Parsed(*this, m_sequences, number, "seq", "sequence"); }

Pack* PackOf(const std::string& module)
{
    auto found = g_packs.find(module);
    if (found == g_packs.end())
    {
        found = g_packs.emplace(module, Load(module)).first;
    }
    return found->second.get();
}

bool AnyPack()
{
    for (const auto& [module, pack] : g_packs)
    {
        if (pack)
        {
            return true;
        }
    }
    return false;
}

const ClassChoice* ChoiceOf(int cls)
{
    if (!g_choicesRead)
    {
        ReadChoices();
    }
    auto found = g_choices.find(cls);
    return found == g_choices.end() ? nullptr : &found->second;
}
}  // namespace Re4Enemies
