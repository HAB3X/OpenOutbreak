// Which picture is due when (ps2/movie.h Schedule).
//
// The arithmetic, for the 29.97 pictures a second every Outbreak movie has on a 59.94 Hz screen: the picture number is
// blanks x (1001 / 60000) x (30000 / 1001) = blanks / 2, so each picture stays for two vertical blanks, as on the PS2
#include "ps2/movie.h"

namespace Ps2::Movie
{
namespace
{
// The picture of `movie` due `blanks` vertical blanks after it began (may be past its last one)
uint64_t FrameAt(const Info& movie, uint64_t blanks)
{
    return blanks * Schedule::BlankDen * movie.fpsNum / (Schedule::BlankNum * movie.fpsDen);
}
}

void Schedule::Reset() { *this = Schedule(); }

void Schedule::Entry(const Info* movie)
{
    // A queue that ran dry while playing was waiting on its last picture: the new movie begins now
    const bool wasWaiting = m_state == State::Playing && m_queue.empty();
    m_queue.push_back(movie);
    if (wasWaiting)
    {
        m_blanks = 0;
        m_frame = 0;
        m_plays++;
    }
}

void Schedule::Start()
{
    // Starting takes the release back (Sofdec's start switches linked playing on again)
    m_released = false;
    if (m_state == State::Stopped || m_state == State::Ended)
    {
        m_state = State::Preparing;
        m_prepare = PrepareBlanks;
    }
}

void Schedule::Blank()
{
    if (m_paused)
    {
        return;
    }
    if (m_state == State::Preparing)
    {
        if (--m_prepare == 0)
        {
            // The first picture of the first movie is due at once
            m_state = State::Playing;
            m_blanks = 0;
            m_frame = 0;
            if (!m_queue.empty())
            {
                m_plays++;
            }
        }
        return;
    }
    if (m_state != State::Playing)
    {
        return;
    }
    if (m_queue.empty())
    {
        // Waiting for more: a release that comes while waiting ends the playing
        if (m_released)
        {
            m_state = State::Ended;
        }
        return;
    }
    m_blanks++;
    Settle();
}

// After time moved: steps over every movie that has finished, then sets the picture that is due
void Schedule::Settle()
{
    while (true)
    {
        const Info& movie = *m_queue.front();
        const uint64_t frame = FrameAt(movie, m_blanks);
        if (frame < movie.frames)
        {
            m_frame = static_cast<uint32_t>(frame);
            return;
        }
        // This movie is over, at this very blank (time moves one blank at a call): the next one begins on it, with no gap
        m_blanks = 0;
        const Info* finished = m_queue.front();
        m_queue.pop_front();
        if (m_loop)
        {
            m_queue.push_back(finished);
        }
        if (m_queue.empty())
        {
            // The last picture stays on screen
            m_frame = movie.frames - 1;
            if (m_released)
            {
                m_state = State::Ended;
            }
            return;
        }
        m_plays++;
    }
}
}
