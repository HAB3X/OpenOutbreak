// Named rule sets (rule_sets.h)
#include "rule_sets.h"

#include "mod_settings.h"
#include "native_settings.h"
#include "rules.h"

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace RuleSets
{
namespace
{
struct Set
{
    std::string name; // "" for a free slot
    std::vector<int> values;
};
std::array<Set, Slots> g_sets;
std::string g_folder;
// The row's choices: Custom, then each slot (its name, or "(empty)")
std::array<std::string, Slots + 1> g_text;
std::array<const char*, Slots + 2> g_labels;

void Labels()
{
    g_text[0] = "Custom";
    for (int i = 0; i < Slots; i++)
    {
        g_text[static_cast<size_t>(i) + 1] = g_sets[static_cast<size_t>(i)].name.empty() ? "(empty)" : g_sets[static_cast<size_t>(i)].name;
    }
    for (size_t i = 0; i < g_text.size(); i++)
    {
        g_labels[i] = g_text[i].c_str();
    }
    g_labels[g_text.size()] = nullptr;
}

std::string Path() { return g_folder + "/rulesets.txt"; }

void Write()
{
    if (g_folder.empty())
    {
        return;
    }
    std::ofstream out(Path());
    for (const Set& set : g_sets)
    {
        if (set.name.empty())
        {
            continue;
        }
        out << set.name << "|";
        for (size_t i = 0; i < set.values.size(); i++)
        {
            out << (i != 0 ? "," : "") << set.values[i];
        }
        out << "\n";
    }
    Labels();
}

int ReadRow() { return Matching() + 1; }

void WriteRow(int choice)
{
    if (choice >= 1 && choice <= Slots && !g_sets[static_cast<size_t>(choice) - 1].name.empty())
    {
        Rules::Restore(g_sets[static_cast<size_t>(choice) - 1].values);
    }
}

std::string Accept(const std::string& name)
{
    std::string problem;
    SaveCurrent(name, problem);
    return problem;
}

// The two rows that act: a choice that is "Save" or "Delete" when it is stepped to, and is at "-" again when read
const char* const SaveChoices[] = {"-", "Save", nullptr};
const char* const DeleteChoices[] = {"-", "Delete", nullptr};

void WriteSave(int choice)
{
    if (choice == 1)
    {
        const int now = Matching();
        NativeSettings::AskText("NAME THIS RULE SET", now >= 0 ? NameOf(now) : std::string(), NameMax, Accept);
    }
}

void WriteDelete(int choice)
{
    if (choice == 1)
    {
        if (const int now = Matching(); now >= 0)
        {
            Delete(now);
        }
    }
}

int ReadNothing() { return 0; }
}

void AddSettings()
{
    Labels();
    ModSettings::Add({"Difficulty", "Rule sets", "Rule set",
                      "Puts back the numbers of a rule set you saved; Custom is the numbers as they are now", g_labels.data(), 0, ReadRow, WriteRow});
    ModSettings::Add({"Difficulty", nullptr, "Save these numbers as a rule set",
                      "Asks for a name and keeps all the numbers below under it (up to 8 sets; the same name replaces a set)", SaveChoices, 0,
                      ReadNothing, WriteSave});
    ModSettings::Add({"Difficulty", nullptr, "Delete the rule set shown", "Forgets the saved set whose numbers are the ones now", DeleteChoices, 0,
                      ReadNothing, WriteDelete});
}

void Load(const char* folder)
{
    g_folder = folder != nullptr ? folder : "";
    for (Set& set : g_sets)
    {
        set = Set{};
    }
    std::ifstream in(Path());
    std::string line;
    size_t slot = 0;
    const size_t count = Rules::Snapshot().size();
    while (slot < g_sets.size() && std::getline(in, line))
    {
        const size_t bar = line.rfind('|');
        if (bar == std::string::npos || !Check(line.substr(0, bar)).empty())
        {
            continue;
        }
        Set set;
        set.name = line.substr(0, bar);
        std::stringstream numbers(line.substr(bar + 1));
        std::string number;
        while (std::getline(numbers, number, ','))
        {
            set.values.push_back(std::atoi(number.c_str()));
        }
        if (set.values.size() == count)
        {
            g_sets[slot++] = set;
        }
    }
    Labels();
}

std::string Check(const std::string& name)
{
    if (name.empty())
    {
        return "A rule set needs a name";
    }
    if (name.size() > static_cast<size_t>(NameMax))
    {
        return "At most 16 letters";
    }
    for (const char ch : name)
    {
        const bool plain = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == ' ' || ch == '.' || ch == '_' || ch == '-';
        if (!plain)
        {
            return "Letters, digits, space . _ - only";
        }
    }
    return name.front() == ' ' || name.back() == ' ' ? "No space at either end" : "";
}

bool SaveCurrent(const std::string& name, std::string& problem)
{
    problem = Check(name);
    if (!problem.empty())
    {
        return false;
    }
    size_t target = g_sets.size();
    for (size_t i = 0; i < g_sets.size(); i++)
    {
        if (g_sets[i].name == name)
        {
            target = i;
            break;
        }
        if (g_sets[i].name.empty() && target == g_sets.size())
        {
            target = i;
        }
    }
    if (target == g_sets.size() || (!g_sets[target].name.empty() && g_sets[target].name != name))
    {
        problem = "All 8 slots are used: delete one first";
        return false;
    }
    g_sets[target] = {name, Rules::Snapshot()};
    Write();
    return true;
}

int Matching()
{
    const std::vector<int> now = Rules::Snapshot();
    for (size_t i = 0; i < g_sets.size(); i++)
    {
        if (!g_sets[i].name.empty() && g_sets[i].values == now)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string NameOf(int slot) { return g_sets[static_cast<size_t>(slot)].name; }

void Delete(int slot)
{
    g_sets[static_cast<size_t>(slot)] = Set{};
    Write();
}
}
