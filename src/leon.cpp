#include "leon.h"

#include "mods.h"
#include "original.h"
#include "re4_pack.h"

#include "ps2/iop.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <utility>
#include <vector>
#include <filesystem>
#include <string>

namespace Leon
{
namespace
{
// The select (the demo overlay's state, its address in this word; its byte 4 which screen: 8 scenarios, 9 the character
// select, 10 the partners')
constexpr uint32_t SelectStatePointer = 0x3065FC;
constexpr uint8_t ScenarioSelect = 8, CharacterSelect = 9;
// The select's list of unlocked special characters: their count and the entries (the select's state +30068, +30072, u32s)
constexpr uint32_t ListCount = 30068, ListEntries = 30072;
// The collection's unlocked bits (128): the select's list is built from them, a bit an entry
constexpr uint32_t UnlockMask = 0x301D60 + 12;
constexpr uint32_t Entry = 127;
// The control block's (a0's) choice: +12 the carousel's figure (8 the special characters), +13 the special list's entry
constexpr uint32_t Figure = 12, SpecialChoice = 13;
constexpr uint8_t SpecialFigure = 8;
// The select's sprites (the state's +11636, 72 bytes each) and their colour (+68: RGBA, 0x80 a channel's 1.0): the figure strip's
// ninth figure is sprite 10, which the select's step (0x546500) colours FF FF FF FF while it's highlighted, the special
// characters' silhouette's white flash (seen: the others stay 80 80 80 FF), which doubles a figure's colour and alpha
constexpr uint32_t Sprites = 11636, SpriteSize = 72, SpriteColour = 68, SpecialFigureSprite = 10;
constexpr uint32_t FigureColour = 0xFF808080;
// The portrait on the select's right side: sprite 18, +2 shown, +48 its picture (select.tex's 7-14, one a character), drawn by
// the select's step (0x546500) through its sprite draw (0x548A00), which it skips for the special characters' figure; his is
// the picture his patch appends, 27 (tools/guest/re4_leon.py's portrait)
constexpr uint32_t PortraitSprite = 18, SpriteShown = 2, SpritePicture = 48;
constexpr uint16_t HisPortrait = 27;
constexpr uint32_t SpriteDrawAt = 0x548A00;
// The select's pictures loaded (0x1D5500: a0 a table of where each TIM2 file is in the .tex, a1 where they go, a2 how many,
// each the texture 16896 + its number): select.tex's 27 (the demo overlay's table at 0x559540), his the 28th, at the end of
// the original's 1484992 bytes on the .tex's 0x80 (tools/guest/re4_leon.py's portrait and TEX_ALIGN), from his table in the
// extra memory's last page
constexpr uint32_t SelectTextures = 0x559540, SelectTextureCount = 27, HisTextureAt = 0x16A900;
constexpr uint32_t HisTextureTable = 0x03FFFE00;
// The player's voice, Kevin's: CRI's ADX partition 5, adxsnd.afs's vo00100.afs (his 1000 lines). His lines are in partition
// 1, NETBIO01.DAT's pl00_vo.afs, in its empty files from 607 (tools/guest/re4_leon.py's LINES, in this order: the game knows
// that archive as its 997 files). HisLineFor holds the line of his for each of Kevin's, a letter each ('A' his first),
// made by tools/guest/re4_leon_voice_map.py from Kevin's lines' words (his grunts for Kevin's, "Wait." for "wait!", "Follow
// me." for "come on!"...)
constexpr uint32_t KevinVoice = 5, KevinLines = 1000, HisVoice = 1, HisFirstLine = 607;
constexpr char HisLineFor[] =
    "PQQNNNNNNIIINNNNNNNNNNNKNNNIINNNNNNNPQQPNONNNNNNPQQPNNIINNNNNNNNNNNNNNNNNNNNNQPQNNNNKKDCABJNANNNNNNN"
    "ABDCABDCAQNNNNINNPQNNNNNNNNNNNQQPNNNNNNNABDCABDCABNNNNNQPQQPOOOOOOOOHHOOOOHHHHOOPQQPQBPCAPDCABPPQQPQ"
    "EPQQPEEPQQPFQPQQPQOFFKEEQFFJOOFPQQPOOOOLNOMLONNLMPOOKNQLMLMLMLMLMQQPQQIINNNNNQQPNNAOMPQQPQMLMLMLMLML"
    "ABQCQQDQQBDCABDCAOOCAIINPQQPQBOCHBDCPQMLQLMQMLMLMLMKMLPQQPQQJJJLMLEEENNNJJJJJJJQQBDCEEEEEEJJGIQOEQQP"
    "NFJQQJNQPQDNNJMKAKMLMLMJNKAKAONPANQLANOLNKQQJQDCPQPNPPQNNNQPQQPQQGGGGGGGGQPQQPQQIIIINQPPPKKKKKKKQKKQ"
    "FJJNIQAPQQHPPPQPPQQPPIPQQIPIIIQPQQPQQPQQPJOIQQPQQPQQPQQPQQPQJOAQPQQPQQOQQPQQPQQPAJALMKAKJKOOINONQLPC"
    "OOOKOONNNNOOOOOOOOOONNAKOOOOAKOOOOOOOOOOOONNNNNNNNNNNNAKNNNNNNQQQQOOOOOOOOOOOOOOOKOOOOOOOOOONNAKAKJJ"
    "JJAJJJJJJJNCABGLJLDLMLMNJEMLNNJNFLFNGGFKJKENPKENNKAKFEFOJJOOMLIKEBANOKMLMKAKOFOFFHHHQQIQOKIOKKJKANPG"
    "GPNGPPNJIKKQNKMNJFONNLOCJKNNHHAKQKQNNNOOOOQPPNNJJNQQNGJGNKOKNPNKJJJNOKMNNKAOJJMNQKEQQBAOMINKNNGKAFJL"
    "NKGLAKGOOODKAKMKANANFPJJAKANAOAJAKMQAQONJIPKOIAOIKDOAKDJJJJJJJJJJJJJJPAKAKPNANAJJJAJNOACOOAGQKQNAKDC";
static_assert(sizeof HisLineFor == KevinLines + 1, "a line of his for each of Kevin's");
// The setup block the select fills (game_005ba5a0 copies it into the characters' records): the player's character type,
// costume, and NPC number + 1 (0: none)
constexpr uint32_t SetupType = 0x2F88B8, SetupCostume = 0x2F88BC, SetupNpc = 0x2F88C0;
constexpr uint8_t LeonType = 0, LeonCostume = 1;
// His strings where the game reads them: the extra main memory's last page, past the models' heap (src/guest_weapons.h). His
// card's lines in the special characters' card's place, as the select draws them for an NPC (seen): "NPC" (0x5604B8), "Age: ?"
// (0x5604C0), the height and weight formatted into its buffer (0x5622B1), "???" (0x5604F0); "\x81\x40" the card's own
// full-width space
constexpr uint32_t NameAt = 0x03FFFF00;
// The status screen's name labels: a cell of cockpit.tex picture 0 each, 8 bytes a character type from type 0's (u, v, width,
// height, 4 zeroes; the game's module's data, seen in play): type 0's is KEVIN's cell, his the free cell his patch writes
// LEON into (tools/guest/re4_leon.py's NAME_CELL). Changed only when it holds one of the two, so nothing else is written
constexpr uint32_t NameLabels = 0x6FE63C;
// His motions in place of Kevin's: Kevin's id -> his (tools/guest/re4_leon.py's MOTIONS and his_ids: his RE4 motions, added to
// the banks holding Kevin's), for a record of his (its type and costume) and its lower and upper body (halves 0 and 1: his
// have no face and hands, which keep Kevin's)
constexpr uint32_t RecordType = 0xB98, RecordCostume = 0xBBC, UpperBody = 1;
struct MotionSwap
{
    uint16_t kevin, his;
};
const MotionSwap Motions[] = {{100, 636}, {107, 636}, {101, 637}, {103, 638}, {235, 639}, {234, 640}, {233, 641}};
constexpr uint8_t KevinLabel[8] = {176, 144, 48, 16, 0, 0, 0, 0}, LeonLabel[8] = {120, 132, 48, 16, 0, 0, 0, 0};
const char Name[] = "LEON";
struct CardLine
{
    uint32_t npcString;
    const char* his;
};
const CardLine Card[] = {
    {0x5604B8, "AGENT"},
    {0x5604C0, "Age: 27"},
    {0x5622B1, "Height:178cm\x81\x40Weight: 70kg"},
    {0x5604F0, "A U.S. agent, armed\nwith a handgun."},
};
uint32_t g_control = 0;   // the select's control block (SelectStep's a0)
bool g_patched = false;   // his patch is laid (Patch): without it he'd have Kevin's costume, so he isn't offered

uint32_t SelectState()
{
    uint32_t state = rd32(SelectStatePointer);
    return state >= 0x100000 && state < 0x2000000 ? state : 0;
}

// Whether his hooks act in play: his patch is laid, and the scenario is not the untouched game. The rules page never offers
// Classic (PS2) with him picked (Chosen, src/original.h), so the second half is a backstop: if the gate is ever on, no hook
// of his changes a motion, a voice or a label
bool Acting() { return g_patched && !Mods::Original(); }

uint32_t MaskWord() { return UnlockMask + (Entry >> 5) * 4; }
uint32_t MaskBit() { return 1u << (Entry & 31); }

bool g_bitSet = false;

void KeepBit(bool wanted)
{
    if (wanted && !g_bitSet)
    {
        wr32(MaskWord(), rd32(MaskWord()) | MaskBit());
        g_bitSet = true;
    }
    else if (!wanted && g_bitSet)
    {
        wr32(MaskWord(), rd32(MaskWord()) & ~MaskBit());
        g_bitSet = false;
    }
}

// A patch file's head: its magic and version (3: files moved, ps2-native-runtime's disc.cpp)
constexpr uint32_t PatchMagic = 0x54415044, MovingVersion = 3;
// The member his patch adds to romdata.afs (tools/guest/re4_leon.py's TAG): its name in a moving patch is his
constexpr char Tag[] = "LEON.TAG";

// (version, whether it names his marker) of the patch file at `path`; version 0 when it can't be read
std::pair<uint32_t, bool> PatchKind(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    uint32_t head[2] = {};
    if (data.size() < sizeof head)
        return {0, false};
    std::memcpy(head, data.data(), sizeof head);
    if (head[0] != PatchMagic)
        return {0, false};
    const char *begin = data.data(), *end = begin + data.size();
    return {head[1], std::search(begin, end, Tag, Tag + sizeof Tag - 1) != end};
}
}  // namespace

const char* Patch(const char* const* given, int count)
{
    static std::string path;
    if (Re4Pack::Folder().empty())
        return nullptr;
    for (int i = 0; i < count; i++)
    {
        const auto [version, his] = PatchKind(given[i]);
        if (version != MovingVersion)
            continue;
        g_patched = his;
        Ps2::Log("leon: %s moves the disc's files, %s", given[i], his ? "with him in it" : "without him: he isn't on the select");
        return nullptr;
    }
    const std::filesystem::path patch = Re4Pack::Folder() / "leon-file1.patch";
    std::error_code error;
    if (!std::filesystem::exists(patch, error))
    {
        Ps2::Log("leon: no %s (tools/guest/re4_leon.py builds it): he isn't on the select", patch.c_str());
        return nullptr;
    }
    path = patch.string();
    g_patched = true;
    return path.c_str();
}

bool Highlighted();

// His portrait on the select's right side while he's highlighted, drawn by the select's own sprite draw (0x548A00) before the
// select's step draws the rest, as the others' is (the step skips it for the special characters' figure)
void DrawPortrait(Ps2Cpu* c, uint32_t state)
{
    if (!state || rd8(state + 4) != CharacterSelect || !Highlighted())
        return;
    const uint32_t portrait = state + Sprites + PortraitSprite * SpriteSize;
    wr16(portrait + SpriteShown, 1);
    wr16(portrait + SpritePicture, HisPortrait);
    const Ps2Cpu saved = *c;
    c->r[4].sd[0] = static_cast<int32_t>(state);
    c->r[5].sd[0] = static_cast<int32_t>(portrait);
    c->r[6].sd[0] = 1;
    ps2_call(c, SpriteDrawAt);
    *c = saved;
}

void SelectStep(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t control = c->r[4].uw[0];
    g_control = control;
    const uint32_t state = SelectState();
    const uint8_t screen = state ? rd8(state + 4) : 0;
    // his bit only while the scenario and character selects are up: the character select's list holds him; the partners'
    // select (and every save) never sees it
    KeepBit(g_patched && (screen == ScenarioSelect || screen == CharacterSelect));
    DrawPortrait(c, state);
    const uint8_t typeBefore = rd8(SetupType);
    const uint16_t npcBefore = rd16(SetupNpc);
    original(c);
    if (!state || screen != CharacterSelect || !g_patched)
        return;
    // his figure (his patch's, in the silhouette's place) drawn as the others are, highlighted or not
    wr32(state + Sprites + SpecialFigureSprite * SpriteSize + SpriteColour, FigureColour);
    if (rd8(control + Figure) != SpecialFigure)
        return;
    const uint8_t choice = rd8(control + SpecialChoice);
    if (choice >= rd32(state + ListCount) || rd32(state + ListEntries + 4 * choice) != Entry)
        return;
    // chosen: the confirm wrote his list entry's row (beyond the table: not a character) into the setup block
    if (rd8(SetupType) != typeBefore || rd16(SetupNpc) != npcBefore)
    {
        wr8(SetupType, LeonType);
        wr8(SetupCostume, LeonCostume);
        wr16(SetupNpc, 0);
        Ps2::Log("leon: chosen (character type %u, costume %u)", LeonType, LeonCostume);
    }
}

bool Chosen() { return g_patched && rd8(SetupType) == LeonType && rd8(SetupCostume) == LeonCostume; }

void Frame()
{
    const bool his = Chosen() && Acting();
    uint8_t* label = ps2_mem + NameLabels;
    if (std::memcmp(label, his ? KevinLabel : LeonLabel, sizeof KevinLabel) == 0)
        std::memcpy(label, his ? LeonLabel : KevinLabel, sizeof KevinLabel);
}

bool Highlighted()
{
    const uint32_t state = SelectState();
    if (!state || rd8(state + 4) != CharacterSelect || !g_control || rd8(g_control + Figure) != SpecialFigure)
        return false;
    const uint8_t choice = rd8(g_control + SpecialChoice);
    return choice < rd32(state + ListCount) && rd32(state + ListEntries + 4 * choice) == Entry;
}

void Text(Ps2Cpu* c, Ps2Function next)
{
    if (Highlighted() && 0x02000000u + ps2_extra_ram() >= NameAt + 0x100)
    {
        uint32_t at = NameAt + sizeof Name;
        for (const CardLine& line : Card)
        {
            const size_t bytes = std::strlen(line.his) + 1;
            if (c->r[4].uw[0] == line.npcString)
            {
                std::memcpy(ps2_mem + at, line.his, bytes);
                c->r[4].ud[0] = at;
                break;
            }
            at += static_cast<uint32_t>(bytes);
        }
    }
    next(c);
}

void MotionStart(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0], half = c->r[7].uw[0];
    if (Acting() && half <= UpperBody && rd8(record + RecordType) == LeonType && rd8(record + RecordCostume) == LeonCostume)
    {
        for (const MotionSwap& swap : Motions)
        {
            if (c->r[6].uw[0] == swap.kevin)
            {
                c->r[6].ud[0] = swap.his;
                break;
            }
        }
    }
    original(c);
}

void TexturesLoad(Ps2Cpu* c, Ps2Function original)
{
    if (g_patched && c->r[4].uw[0] == SelectTextures && c->r[6].uw[0] == SelectTextureCount &&
        0x02000000u + ps2_extra_ram() >= HisTextureTable + 4 * (SelectTextureCount + 1))
    {
        std::memcpy(ps2_mem + HisTextureTable, ps2_mem + SelectTextures, 4 * SelectTextureCount);
        wr32(HisTextureTable + 4 * SelectTextureCount, HisTextureAt);
        c->r[4].ud[0] = HisTextureTable;
        c->r[6].ud[0] = SelectTextureCount + 1;
    }
    original(c);
}

void VoiceStart(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t file = c->r[6].uw[0];
    if (Acting() && c->r[5].uw[0] == KevinVoice && file < KevinLines && Chosen())
    {
        c->r[5].ud[0] = HisVoice;
        c->r[6].ud[0] = HisFirstLine + static_cast<uint32_t>(HisLineFor[file] - 'A');
        Ps2::Log("leon: his line %u for Kevin's %u", c->r[6].uw[0], file);
    }
    original(c);
}

void NpcName(Ps2Cpu* c, Ps2Function original)
{
    if (c->r[4].uw[0] != Entry || NameAt + sizeof Name > 0x02000000u + ps2_extra_ram())
    {
        original(c);
        return;
    }
    std::memcpy(ps2_mem + NameAt, Name, sizeof Name);
    c->r[2].ud[0] = NameAt;
}
}  // namespace Leon
