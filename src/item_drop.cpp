#include "item_drop.h"

#include "pointer.h"

namespace ItemDrop
{
namespace
{
constexpr uint8_t PartItems = 1;     // gMenu.part: the items have the controls
constexpr uint8_t StepCursor = 0;    // gMenu.partStep: the cursor moves over the items
constexpr uint8_t StepActions = 1;   // ... an item's list of actions is open
constexpr uint8_t DepthActions = 1;  // gItemCursor.depth: the list of actions
constexpr uint8_t DepthQuestion = 2; // ... the action's own question
// The lists that open for a partner's item (asking for it): not lists of actions, so Combine is never looked for in them
bool PartnerList(uint8_t kind) { return kind == 0x0F || kind == 0x10 || kind == 0x11; }
}

int RowOfKind(const uint8_t (&kinds)[8], uint8_t kind)
{
    for (int row = 0; row < 8 && kinds[row] != 0; row++)
    {
        if (kinds[row] == kind)
        {
            return row;
        }
    }
    return -1;
}

void Plan::Start(Kind kind, int from, int to, int who)
{
    m_kind = kind;
    m_from = from;
    m_to = to;
    m_who = who;
    m_waited = 0;
    m_stage = Stage::Pick;
}

Step Plan::Advance(const Menu& menu)
{
    Step step;
    if (m_stage == Stage::Idle)
    {
        return step;
    }
    // Every stage but the first waits for the game; one that waits too long is given up
    if (++m_waited > PatienceBlanks)
    {
        m_stage = Stage::Idle;
        return step;
    }
    switch (m_stage)
    {
    case Stage::Idle:
        break;
    case Stage::Pick:
        // Only from the screen at rest: the cursor on the items, no list open
        if (menu.part != PartItems || menu.partStep != StepCursor)
        {
            break;
        }
        step.setItem = true;
        step.item = static_cast<uint8_t>(m_from);
        step.setShown = true;
        if (m_kind == Kind::Request)
        {
            // The partner's item, confirmed: the game opens its own "ask for this item?" list, which the player answers
            step.shown = static_cast<uint8_t>(m_who);
            step.press = Pointer::Circle;
            m_stage = Stage::Idle;
        }
        else if (m_kind == Kind::Present)
        {
            // The player's item with Square: the game's own way of holding an item out to a partner
            step.shown = menu.player;
            step.press = Pointer::Square;
            m_stage = Stage::Idle;
        }
        else
        {
            step.shown = menu.player;
            step.press = Pointer::Circle;
            m_stage = Stage::WaitActions;
            m_waited = 0;
        }
        break;
    case Stage::WaitActions:
        if (menu.partStep != StepActions || menu.depth != DepthActions || PartnerList(menu.listKind) || m_waited < PressGapBlanks)
        {
            break;
        }
        if (const int row = RowOfKind(menu.kinds, CombineKind); row >= 0)
        {
            step.setAction = true;
            step.action = static_cast<uint8_t>(row);
            step.press = Pointer::Circle;
            m_stage = Stage::WaitTarget;
            m_waited = 0;
        }
        else
        {
            // This item has no Combine: the list is closed again (the game's cancel), and the drop does nothing
            step.press = Pointer::Cross;
            m_stage = Stage::Idle;
        }
        break;
    case Stage::WaitTarget:
        if (menu.depth != DepthQuestion || m_waited < PressGapBlanks)
        {
            break;
        }
        step.setTarget = true;
        step.target = static_cast<uint8_t>(m_to);
        step.press = Pointer::Circle;
        m_stage = Stage::Idle;
        break;
    }
    return step;
}
}
