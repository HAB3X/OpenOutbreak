// The mods' rows in the PC menus (mod_settings.h)
#include "mod_settings.h"

#include "original.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace ModSettings
{
namespace
{
// The runtime's settings take plain functions: one pair per row, made for every index up to this
constexpr int RowCapacity = 256;

std::array<Row, RowCapacity> g_rows;
std::array<std::atomic<int>, RowCapacity> g_choices;
// What each row reads as while the Original gate is on (-1: the player's own choice, a row the gate leaves alone)
std::array<int, RowCapacity> g_original;
int g_count = 0;

template <int I>
int Get()
{
    return g_rows[I].read != nullptr ? g_rows[I].read() : g_choices[I].load();
}

template <int I>
void Set(int choice)
{
    if (g_rows[I].write != nullptr)
    {
        g_rows[I].write(choice);
    }
    g_choices[I].store(choice);
}

template <int I>
int Visible()
{
    // (a row the Original gate holds does nothing while the gate is on: it is off its page until the gate clears)
    if (Mods::Original() && g_original[I] >= 0)
    {
        return 0;
    }
    return g_rows[I].visible == nullptr || g_rows[I].visible() ? 1 : 0;
}

template <int... I>
constexpr std::array<int (*)(void), RowCapacity> Visibles(std::integer_sequence<int, I...>)
{
    return {&Visible<I>...};
}

template <int... I>
constexpr std::array<int (*)(void), RowCapacity> Getters(std::integer_sequence<int, I...>)
{
    return {&Get<I>...};
}

template <int... I>
constexpr std::array<void (*)(int), RowCapacity> Setters(std::integer_sequence<int, I...>)
{
    return {&Set<I>...};
}

const std::array<int (*)(void), RowCapacity> g_getters = Getters(std::make_integer_sequence<int, RowCapacity>{});
const std::array<int (*)(void), RowCapacity> g_visibles = Visibles(std::make_integer_sequence<int, RowCapacity>{});
const std::array<void (*)(int), RowCapacity> g_setters = Setters(std::make_integer_sequence<int, RowCapacity>{});
}

int Add(const Row& row)
{
    if (g_count >= RowCapacity)
    {
        std::fprintf(stderr, "mod settings: more than %d rows (\"%s\")\n", RowCapacity, row.name);
        std::abort();
    }
    g_rows[g_count] = row;
    g_choices[g_count].store(row.initial);
    g_original[g_count] = row.initial;
    return g_count++;
}

int AddKept(const Row& row)
{
    const int index = Add(row);
    g_original[static_cast<size_t>(index)] = -1;
    return index;
}

void OriginalIs(int index, int choice)
{
    if (choice < 0 || choice >= ChoiceCount(index))
    {
        std::fprintf(stderr, "mod settings: \"%s\" has no choice %d to be the original game's\n", g_rows[static_cast<size_t>(index)].name, choice);
        std::abort();
    }
    g_original[static_cast<size_t>(index)] = choice;
}

int Count() { return g_count; }
int Capacity() { return RowCapacity; }

bool ParkedOffered()
{
    static const bool on = std::getenv("BH_PARKED") != nullptr;
    return on;
}

int Choice(int index)
{
    const int original = g_original[static_cast<size_t>(index)];
    return Mods::Original() && original >= 0 ? original : Stored(index);
}

int Stored(int index) { return g_choices[static_cast<size_t>(index)].load(); }

int Initial(int index) { return g_rows[static_cast<size_t>(index)].initial; }

int ChoiceCount(int index)
{
    int n = 0;
    while (g_rows[static_cast<size_t>(index)].choices[n] != nullptr)
    {
        n++;
    }
    return n;
}

namespace
{
const char* const HideShow[] = {"Hide", "Show", nullptr};
}

int AddFold(const char* tab, const char* group, const char* name, const char* description, bool (*visible)(), const char* alsoTab)
{
    return Add({tab, group, name, description, HideShow, 0, nullptr, nullptr, visible, alsoTab});
}

bool Shown(int fold) { return g_choices[static_cast<size_t>(fold)].load() != 0; }

void Put(int index, int choice) { g_setters[static_cast<size_t>(index)](choice); }

int Find(const char* tab, const char* name)
{
    for (int i = 0; i < g_count; i++)
    {
        if (std::strcmp(g_rows[static_cast<size_t>(i)].tab, tab) == 0 && std::strcmp(g_rows[static_cast<size_t>(i)].name, name) == 0)
        {
            return i;
        }
    }
    return -1;
}

int ChoiceNamed(int index, const char* label)
{
    for (int n = 0; g_rows[static_cast<size_t>(index)].choices[n] != nullptr; n++)
    {
        if (std::strcmp(g_rows[static_cast<size_t>(index)].choices[n], label) == 0)
        {
            return n;
        }
    }
    return -1;
}

std::vector<Ps2GameSetting> Settings(const Ps2GameSetting* others, int otherCount)
{
    std::vector<Ps2GameSetting> settings(others, others + otherCount);
    for (int i = 0; i < g_count; i++)
    {
        const Row& r = g_rows[i];
        const int unsaved = r.read != nullptr;
        const auto visible = g_visibles[i];
        settings.push_back({r.tab, r.name, r.choices, g_getters[i], g_setters[i], r.group, r.description, r.initial, unsaved, visible});
        if (r.alsoTab != nullptr)
        {
            settings.push_back({r.alsoTab, r.name, r.choices, g_getters[i], g_setters[i], r.group, r.description, r.initial, 1, visible});
        }
    }
    return settings;
}
}
