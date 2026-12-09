#include "online_room.h"

#include <map>
#include <mutex>
#include <vector>

namespace OnlineRoom
{
namespace
{
// A rule of the room as the lobby described it: its name, the choice it holds and the choices' names
struct Rule
{
    std::string name;
    int value = -1;
    std::map<int, std::string> choices;
};

std::mutex g_lock;
std::vector<Rule> g_rules;
int g_players = 0, g_maxPlayers = 0;

std::string Text16(const Lobby::Bytes& payload, size_t at)
{
    if (payload.size() < at + 2)
    {
        return "";
    }
    const size_t length = Lobby::Get16(payload, at);
    return payload.size() < at + 2 + length ? "" : std::string(payload.begin() + static_cast<long>(at + 2), payload.begin() + static_cast<long>(at + 2 + length));
}

Rule* RuleAt(size_t index) { return index < g_rules.size() ? &g_rules[index] : nullptr; }

const Rule* RuleNamed(const char* name)
{
    for (const Rule& rule : g_rules)
    {
        if (rule.name == name)
        {
            return &rule;
        }
    }
    return nullptr;
}

std::string ChoiceText(const Rule* rule)
{
    if (rule == nullptr || rule->value < 0)
    {
        return "";
    }
    const auto it = rule->choices.find(rule->value);
    return it == rule->choices.end() ? "" : it->second;
}
}

Lines Describe()
{
    std::lock_guard<std::mutex> lock(g_lock);
    Lines lines;
    const Rule* set = RuleNamed("rule set");
    if (set == nullptr)
    {
        return lines;
    }
    lines.ruleSet = "Rule set|" + ChoiceText(set);
    lines.partners = "AI partners|" + ChoiceText(RuleNamed("ai partners"));
    lines.difficulty = "Difficulty|" + ChoiceText(RuleNamed("difficulty level"));
    lines.players = "Players|" + std::to_string(g_players) + " of " + std::to_string(g_maxPlayers);
    return lines;
}

void Feed(bool sent, const Lobby::Frame& frame)
{
    std::lock_guard<std::mutex> lock(g_lock);
    // What the lobby answers or tells (not what the game asks)
    const bool told = !sent && frame.kind != Lobby::Query;
    const Lobby::Bytes& p = frame.payload;
    switch (frame.cmd)
    {
    case Lobby::Cmd::RuleCount:
        if (told && !p.empty())
        {
            g_rules.assign(p[0], Rule());
        }
        break;
    case Lobby::Cmd::RuleName:
        if (told && !p.empty() && RuleAt(p[0]) != nullptr)
        {
            RuleAt(p[0])->name = Text16(p, 1);
        }
        break;
    case Lobby::Cmd::RuleValue:
        if (told && p.size() >= 2 && RuleAt(p[0]) != nullptr)
        {
            RuleAt(p[0])->value = p[1];
        }
        break;
    case Lobby::Cmd::SetRule:
        // The game chose a value in the Rule screen (the lobby's answer says nothing but that it took it)
        if (sent && p.size() >= 2 && RuleAt(p[0]) != nullptr)
        {
            RuleAt(p[0])->value = p[1];
        }
        break;
    case Lobby::Cmd::ChoiceName:
        if (told && p.size() >= 2 && RuleAt(p[0]) != nullptr)
        {
            RuleAt(p[0])->choices[p[1]] = Text16(p, 2);
        }
        break;
    case Lobby::Cmd::SlotPlayers:
        if (told && p.size() >= 8)
        {
            g_players = static_cast<int>(Lobby::Get16(p, 2));
            g_maxPlayers = static_cast<int>(Lobby::Get16(p, 6));
        }
        break;
    default:
        break;
    }
}

void Reset()
{
    std::lock_guard<std::mutex> lock(g_lock);
    g_rules.clear();
    g_players = g_maxPlayers = 0;
}
}
