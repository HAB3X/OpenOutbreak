#include "inventory_size.h"

#include "mod_settings.h"
#include "partner_ai_world.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace Inventory
{
const Layout File1 = {.world = &PartnerAi::File1, .kind = 0xB98, .screen = 0x23BFBC, .snapshot = 0x720BD5, .tidy = 0x5C15E0};
const Layout File2 = {.world = &PartnerAi::File2, .kind = 0xBB0, .screen = 0x24B22C, .snapshot = 0x767245, .tidy = 0x5C5F40};

namespace
{
constexpr int Players = 4; // the player and three partners: the characters with a row
constexpr int KindYoko = 6, KindCindy = 7;
constexpr int OwnSlots = 4, YokoSlots = 8;
constexpr uint32_t ExtraFirst = 5;     // pack byte of the first of the slots in the character's own item (the pack: four, own, extras)
constexpr int MostExtras = 4;          // what the game's Yoko path keeps there
constexpr uint32_t ScreenPlayer = 5, ScreenCells = 0x3109;
constexpr uint8_t FakeKind = KindYoko;

// With $BH_INV_LOG set, the status screen's calls are written to the game's log (to see what the screen asks, and when)
void Trace(const Layout& layout, const char* what, uint32_t player)
{
    static const bool on = std::getenv("BH_INV_LOG") != nullptr;
    if (on)
    {
        const uint32_t screen = rd32(layout.screen);
        std::fprintf(stderr, "[inventory] %s player=%u cells=%u mode=%u kind=%u\n", what, player,
                     player < 4 && screen != 0 ? rd8(screen + 0x3109 + player) : 0, rd8(layout.world->playMode),
                     player < 4 ? rd8(layout.world->characters + layout.world->characterSize * player + layout.kind) : 0);
    }
}

const char* const SizeLabels[] = {"Game's own", "2", "3", "5", "6", "7", "8", nullptr};
constexpr int SizeValues[] = {0, 2, 3, 5, 6, 7, 8};
int g_rows[Players] = {-1, -1, -1, -1};

// The slots chosen for a character, or 0 when the game's own do: single play only, a record of the four with a row, Cindy's
// extras being herb pouches (so no more than four for her), and a size equal to the game's own being the game's own
int Chosen(const Layout& layout, uint32_t record)
{
    const PartnerAi::Layout& world = *layout.world;
    if (record < world.characters || (record - world.characters) % world.characterSize != 0 || rd8(world.playMode) != 0)
    {
        return 0;
    }
    const uint32_t character = (record - world.characters) / world.characterSize;
    if (character >= Players || g_rows[character] < 0)
    {
        return 0;
    }
    int slots = SizeValues[ModSettings::Choice(g_rows[character])];
    const int kind = rd8(record + layout.kind);
    if (kind == KindCindy)
    {
        slots = std::min(slots, OwnSlots);
    }
    return slots == (kind == KindYoko ? YokoSlots : OwnSlots) ? 0 : slots;
}

uint32_t Slot(const Layout& layout, uint32_t record, int index) { return record + layout.world->pack + static_cast<uint32_t>(index); }

// The room the four slots have left: an item of a class flagged 0x20000 fills two
int FourSlotsUsed(const Layout& layout, uint32_t record)
{
    int used = 0;
    for (int i = 0; i < PartnerAi::CarrySlots; i++)
    {
        const uint8_t item = rd8(Slot(layout, record, i));
        if (item != 0)
        {
            used += PartnerAi::FillsTwoSlots(PartnerAi::ItemClassFlags(*layout.world, item)) ? 2 : 1;
        }
    }
    return used;
}

int ExtraCount(int slots) { return std::clamp(slots - OwnSlots, 0, MostExtras); }

int ExtraFree(const Layout& layout, uint32_t record, int slots)
{
    int free = 0;
    for (int i = 0; i < ExtraCount(slots); i++)
    {
        free += rd8(Slot(layout, record, ExtraFirst + i)) == 0;
    }
    return free;
}

void Tidy(Ps2Cpu* c, const Layout& layout, uint32_t record)
{
    c->r[4].sd[0] = static_cast<int32_t>(record);
    ps2_call(c, layout.tidy);
}

// The record of the character the status screen shows
uint32_t ScreenRecord(const Layout& layout, uint32_t player)
{
    return layout.world->characters + layout.world->characterSize * player;
}

// The cells the status screen has for a character: the slots, and more where items are carried past them
int Cells(const Layout& layout, uint32_t record, int slots)
{
    int need = 0;
    for (int i = 0; i < PartnerAi::CarrySlots; i++)
    {
        if (rd8(Slot(layout, record, i)) != 0)
        {
            need = i + 1;
        }
    }
    for (int i = 0; i < MostExtras; i++)
    {
        if (rd8(Slot(layout, record, ExtraFirst + i)) != 0)
        {
            need = OwnSlots + i + 1;
        }
    }
    return std::min(std::max(slots, need), YokoSlots);
}

// The game's own screen code run with the characters in `players` (a bit each) taken for Yoko where they have more than four
// slots: the code reads the kind to lay out, draw, move over and act on Yoko's extra cells. The kinds are put back after
void AsBackpackCarriers(Ps2Cpu* c, const Layout& layout, unsigned players, Ps2Function original)
{
    uint8_t kinds[Players] = {};
    bool fake[Players] = {};
    for (int player = 0; player < Players; player++)
    {
        const uint32_t record = ScreenRecord(layout, static_cast<uint32_t>(player));
        const uint32_t at = record + layout.kind;
        kinds[player] = rd8(at);
        fake[player] = (players >> player & 1) != 0 && Chosen(layout, record) > OwnSlots && kinds[player] != KindYoko;
        if (fake[player])
        {
            wr8(at, FakeKind);
        }
    }
    original(c);
    for (int player = 0; player < Players; player++)
    {
        if (fake[player])
        {
            wr8(ScreenRecord(layout, static_cast<uint32_t>(player)) + layout.kind, kinds[player]);
        }
    }
}

unsigned PlayerBit(uint32_t player) { return player < static_cast<uint32_t>(Players) ? 1u << player : 0; }
}

void AddSettings()
{
    static const char* const Names[Players] = {"Your inventory slots", "Partner 1 inventory slots", "Partner 2 inventory slots", "Partner 3 inventory slots"};
    static const char* const Descriptions[Players] = {
        "The items you can carry: 2 to 8 (the game's own is 4). More are the extra cells on the status screen. Single play only",
        "The items your first partner can carry: 2 to 8 (the game's own is 4). Cindy keeps her herb case",
        "The items your second partner can carry: 2 to 8 (the game's own is 4). Cindy keeps her herb case",
        "The items your third partner can carry: 2 to 8 (the game's own is 4). Cindy keeps her herb case"};
    for (int n = 0; n < Players; n++)
    {
        g_rows[n] = ModSettings::Add({"Difficulty", n == 0 ? "Inventory" : nullptr, Names[n], Descriptions[n], SizeLabels, 0});
    }
}

const Layout& LayoutOf(const PartnerAi::Layout& world) { return &world == &PartnerAi::File1 ? File1 : File2; }

namespace
{
int RoomLeft(const Layout& layout, uint32_t record)
{
    const int slots = Chosen(layout, record);
    if (slots == 0)
    {
        return PartnerAi::CarrySlots - FourSlotsUsed(layout, record);
    }
    return std::max(0, std::min(slots, PartnerAi::CarrySlots) - FourSlotsUsed(layout, record)) + ExtraFree(layout, record, slots);
}
}

int RoomOf(const PartnerAi::Layout& world, uint32_t record) { return RoomLeft(LayoutOf(world), record); }

void Room(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    const int slots = Chosen(layout, record);
    if (slots == 0)
    {
        original(c);
        return;
    }
    c->r[2].sd[0] = RoomLeft(layout, record);
}

void AddItem(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    const uint32_t item = c->r[5].uw[0] & 0xFF;
    const int slots = Chosen(layout, record);
    if (slots == 0)
    {
        original(c);
        return;
    }
    // The first free of the four, else of the extra ones the slots reach (the room was asked first: nothing here is lost
    // when there was room; the game's own call also leaves an item with no place unplaced)
    const uint8_t index = rd8(layout.world->items + 0x3C * item + 2);
    bool placed = false;
    for (int i = 0; i < PartnerAi::CarrySlots && !placed; i++)
    {
        if (rd8(Slot(layout, record, i)) == 0)
        {
            wr8(Slot(layout, record, i), index);
            placed = true;
        }
    }
    for (int i = 0; i < ExtraCount(slots) && !placed; i++)
    {
        if (rd8(Slot(layout, record, ExtraFirst + i)) == 0)
        {
            wr8(Slot(layout, record, ExtraFirst + i), index);
            placed = true;
        }
    }
    Tidy(c, layout, record);
}

void AddExtraItem(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    const uint32_t item = c->r[5].uw[0] & 0xFF;
    const int slots = Chosen(layout, record);
    if (slots == 0 || rd8(record + layout.kind) == KindCindy)
    {
        original(c);
        return;
    }
    const uint8_t index = rd8(layout.world->items + 0x3C * item + 2);
    for (int i = 0; i < ExtraCount(slots); i++)
    {
        if (rd8(Slot(layout, record, ExtraFirst + i)) == 0)
        {
            wr8(Slot(layout, record, ExtraFirst + i), index);
            break;
        }
    }
    Tidy(c, layout, record);
}

void ExtraRoom(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    const int slots = Chosen(layout, record);
    if (slots == 0 || rd8(record + layout.kind) == KindCindy)
    {
        original(c);
        return;
    }
    c->r[2].sd[0] = ExtraFree(layout, record, slots);
}

void StatusBuild(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    const uint32_t player = c->r[5].uw[0];
    const uint32_t record = ScreenRecord(layout, player);
    const int slots = player < static_cast<uint32_t>(Players) ? Chosen(layout, record) : 0;
    if (slots == 0)
    {
        original(c);
        return;
    }
    Trace(layout, "build before", player);
    AsBackpackCarriers(c, layout, PlayerBit(player), original);
    const uint32_t screen = rd32(layout.screen);
    Trace(layout, "build after", player);
    if (rd8(layout.snapshot + player) == 0) // (a stored copy of the player's items is drawn as it was kept)
    {
        wr8(screen + ScreenCells + player, static_cast<uint8_t>(Cells(layout, record, slots)));
    }
}

void StatusPlayerArgument(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    Trace(layout, "player function", c->r[4].uw[0]);
    AsBackpackCarriers(c, layout, PlayerBit(c->r[4].uw[0]), original);
}

void StatusShownPlayer(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    Trace(layout, "shown player function", rd8(rd32(layout.screen) + ScreenPlayer));
    AsBackpackCarriers(c, layout, PlayerBit(rd8(rd32(layout.screen) + ScreenPlayer)), original);
}

void StatusAllPlayers(Ps2Cpu* c, const Layout& layout, Ps2Function original)
{
    // The layout makes the panel Yoko's size where a player's cell count is her 8, so a player with more than four slots has 8 for
    // the layout's run; the count that fits the slots is put back after
    Trace(layout, "layout", 0);
    const uint32_t screen = rd32(layout.screen);
    uint8_t counts[Players];
    bool raised[Players] = {};
    for (int player = 0; player < Players; player++)
    {
        counts[player] = rd8(screen + ScreenCells + static_cast<uint32_t>(player));
        raised[player] = Chosen(layout, ScreenRecord(layout, static_cast<uint32_t>(player))) > OwnSlots;
        if (raised[player])
        {
            wr8(screen + ScreenCells + static_cast<uint32_t>(player), YokoSlots);
        }
    }
    AsBackpackCarriers(c, layout, (1u << Players) - 1, original);
    for (int player = 0; player < Players; player++)
    {
        if (raised[player])
        {
            wr8(screen + ScreenCells + static_cast<uint32_t>(player), counts[player]);
        }
    }
}
}
