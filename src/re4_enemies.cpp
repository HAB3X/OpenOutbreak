// Resident Evil 4's enemies in Outbreak (re4_enemies.h)
#include "re4_enemies.h"

#include "re4_motion.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace Re4Enemies
{
namespace
{
// File 1's enemies' records (src/re4_objects.cpp), each with its model at +0x34 whose first word points at its skeleton's
// node table, a pointer a node (src/first_person.cpp reads the characters' so); the record's action at +0x520 (u16:
// tools/bh_motion.py). A node (as the skeleton walk game_00192c00 reads it): its world matrix at +0 (rows: where its x, y and
// z axes point, then its place), its local matrix at +0x40 (the same, relative to its parent, the place at +0x70), the
// skeleton's node count in the low half of +0xC0, its index in the low half of +0xC4. The frame counter (src/partner_ai.cpp)
constexpr uint32_t Enemies = 0x3FFCA0, EnemySize = 0xD90, EnemyCount = 50, Model = 0x34, Action = 0x520;
constexpr uint32_t NodeLocal = 0x40, NodeCount = 0xC0, NodeIndex = 0xC4;
constexpr uint32_t FrameCounter = 0x23BA98;
constexpr int NoBone = -1, Hips = -2;

// An enemy's pack (tools/guest/re4_as_enemy.py's write_pack): its RE4 skeleton, the bone each of its model's nodes is (and
// the node's parent), its module's motions by entry
struct Pack
{
    std::filesystem::path folder;
    std::vector<re4::Bone> bones;
    std::vector<int> nodeBone, nodeParent;
    std::map<int, re4::Motion> motions;
};

struct Enemy
{
    int motion = -1;
    float frame = 0;
    uint32_t lastCounter = 0;
};

Pack* g_pack = nullptr;
Enemy g_enemies[EnemyCount];

Pack* LoadPack()
{
    static bool tried = false;
    if (tried)
    {
        return g_pack;
    }
    tried = true;
    const char* folder = std::getenv("BH_RE4_PACK");
    if (folder == nullptr)
    {
        return nullptr;
    }
    auto pack = new Pack{std::filesystem::path(folder)};
    std::ifstream bones(pack->folder / "bones.txt"), nodes(pack->folder / "nodes.txt");
    re4::Bone b;
    while (bones >> b.parent >> b.rest[0] >> b.rest[1] >> b.rest[2])
    {
        pack->bones.push_back(b);
    }
    int bone, parent;
    while (nodes >> bone >> parent)
    {
        pack->nodeBone.push_back(bone);
        pack->nodeParent.push_back(parent);
    }
    if (pack->bones.empty() || pack->nodeBone.empty())
    {
        fprintf(stderr, "re4 enemies: %s has no bones.txt or nodes.txt (tools/guest/re4_as_enemy.py writes them)\n", folder);
        delete pack;
        return nullptr;
    }
    fprintf(stderr, "re4 enemies: %zu bones, %zu nodes from %s\n", pack->bones.size(), pack->nodeBone.size(), folder);
    g_pack = pack;
    return g_pack;
}

const re4::Motion* MotionOf(Pack& pack, int number)
{
    auto found = pack.motions.find(number);
    if (found != pack.motions.end())
    {
        return &found->second;
    }
    char name[16];
    snprintf(name, sizeof(name), "%03d.fcv", number);
    std::ifstream in(pack.folder / "motions" / name, std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    re4::Motion motion;
    std::string error;
    if (bytes.empty() || !motion.Parse(bytes, error))
    {
        fprintf(stderr, "re4 enemies: motion %d: %s\n", number, bytes.empty() ? "not in the pack" : error.c_str());
        return nullptr;
    }
    return &pack.motions.emplace(number, std::move(motion)).first->second;
}

// The enemy whose skeleton's root `node` is, or -1
int EnemyOf(uint32_t node)
{
    for (uint32_t n = 0; n < EnemyCount; n++)
    {
        uint32_t record = Enemies + EnemySize * n;
        uint32_t model = rd8(record) ? rd32(record + Model) : 0;
        if (model && rd32(model) && rd32(rd32(model)) == node)
        {
            return static_cast<int>(n);
        }
    }
    return -1;
}

// For now the zombie's own actions pick an RE4 motion (tools/guest/re4_as_enemy.py's ACTIONS, by action: walking, standing,
// the lunge, coming in, hit, knocked back, lying, waiting, getting up), until RE4's behaviour drives them
int MotionForAction(uint16_t action)
{
    switch (action)
    {
    case 5:
    case 82:
        return 4;
    case 8:
        return 130;
    case 20:
        return 34;
    case 41:
        return 55;
    case 51:
        return 103;
    case 54:
        return 105;
    default:
        return 1;
    }
}

using Mat3 = float[3][3];

// The skeleton's nodes' local matrices for the pose (RE4's world matrices of its bones, model space, millimetres): a node's
// turn and place relative to its parent node, places in Outbreak's centimetres
void WriteLocals(const Pack& pack, uint32_t table, const std::vector<re4::Mat4>& world)
{
    size_t count = pack.nodeBone.size();
    std::vector<re4::Mat4> node(count);
    for (size_t i = 0; i < count; i++)
    {
        re4::Mat4& m = node[i];
        m = {};
        m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0f;
        int bone = pack.nodeBone[i];
        if (bone == Hips)
        {
            for (int r = 0; r < 3; r++)
            {
                m[r][3] = world[0][r][3] / 10.0f;
            }
        }
        else if (bone >= 0 && static_cast<size_t>(bone) < world.size())
        {
            m = world[static_cast<size_t>(bone)];
            for (int r = 0; r < 3; r++)
            {
                m[r][3] /= 10.0f;
            }
        }
    }
    for (size_t i = 2; i < count; i++)    // nodes 0 and 1, the roots, stay where the game has them
    {
        const re4::Mat4& p = node[static_cast<size_t>(pack.nodeParent[i])];
        const re4::Mat4& m = node[i];
        float r[3][3], t[3];
        for (int a = 0; a < 3; a++)
        {
            for (int b = 0; b < 3; b++)
            {
                r[a][b] = p[0][a] * m[0][b] + p[1][a] * m[1][b] + p[2][a] * m[2][b];   // parent's turn transposed times the node's
            }
            t[a] = p[0][a] * (m[0][3] - p[0][3]) + p[1][a] * (m[1][3] - p[1][3]) + p[2][a] * (m[2][3] - p[2][3]);
        }
        uint32_t at = rd32(table + 4 * static_cast<uint32_t>(i)) + NodeLocal;
        for (int row = 0; row < 3; row++)
        {
            for (int k = 0; k < 3; k++)
            {
                wr32(at + 16 * row + 4 * k, std::bit_cast<uint32_t>(r[k][row]));     // a row: where an axis points
            }
        }
        for (int k = 0; k < 3; k++)
        {
            wr32(at + 0x30 + 4 * k, std::bit_cast<uint32_t>(t[k]));
        }
    }
}
}

void SkeletonWalk(Ps2Cpu* c, Ps2Function original)
{
    uint32_t root = c->r[4].uw[0];
    Pack* pack = (rd32(root + NodeIndex) & 0xFFFF) == 0 ? LoadPack() : nullptr;
    int n = pack && (rd32(root + NodeCount) & 0xFFFF) == pack->nodeBone.size() ? EnemyOf(root) : -1;
    if (n >= 0)
    {
        uint32_t record = Enemies + EnemySize * static_cast<uint32_t>(n);
        Enemy& enemy = g_enemies[n];
        int wanted = MotionForAction(rd16(record + Action));
        uint32_t counter = rd32(FrameCounter);
        if (wanted != enemy.motion)
        {
            enemy.motion = wanted;
            enemy.frame = 0;
        }
        else
        {
            enemy.frame += static_cast<float>(counter - enemy.lastCounter);
        }
        enemy.lastCounter = counter;
        if (const re4::Motion* motion = MotionOf(*pack, enemy.motion))
        {
            float last = std::max(1.0f, static_cast<float>(motion->last));
            enemy.frame = std::fmod(enemy.frame, last);
            std::vector<re4::Mat4> world;
            re4::Pose(pack->bones, *motion, enemy.frame, world);
            WriteLocals(*pack, rd32(rd32(record + Model)), world);
        }
    }
    original(c);
}
}
