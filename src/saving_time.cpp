#include "saving_time.h"

#include <cmath>

namespace SavingTime
{
bool SkipAllowed(bool optionOn, bool singlePlay, bool inScene) { return optionOn && singlePlay && inScene; }

float RoomChangeWatcher::Update(const Sample& s)
{
    const uint8_t previous = m_previousPhase;
    m_previousPhase = s.phase;
    if (!s.optionOn || !s.singlePlay || !s.gameRunning)
    {
        m_outDone = false;
        m_inPending = false;
        return 0.0f;
    }
    if (s.phase == PhaseChangeRoom)
    {
        // Step 0 starts the fade out and step 1 waits for it: at step 1 the fade runs at the original's pace. A fade whose step is
        // already the quicker one or more is left alone.
        if (s.step == 1 && !m_outDone && s.fadeMode == FadeRising && s.fadeStep > 0.0f && s.fadeStep < 1.0f / QuickFadeOutFrames)
        {
            m_outDone = true;
            m_inPending = true;
            return s.fadeStep * FadeOutFrames / QuickFadeOutFrames;
        }
        return 0.0f;
    }
    m_outDone = false;
    if (m_inPending && previous == PhaseChangeRoom && s.phase == PhasePlaying)
    {
        // Step 7 has started the fade in, which goes on while the game plays
        m_inPending = false;
        if (s.fadeMode == FadeFalling && s.fadeStep < 0.0f && std::fabs(s.fadeStep) < 1.0f / QuickFadeInFrames)
        {
            return s.fadeStep * FadeInFrames / QuickFadeInFrames;
        }
        return 0.0f;
    }
    if (s.phase != PhasePlaying)
    {
        m_inPending = false;
    }
    return 0.0f;
}
}
