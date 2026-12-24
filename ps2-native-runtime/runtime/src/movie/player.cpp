// The converted movies' player (ps2/movie.h Player): the schedule says which picture is due, the reader and the decoder
// make it, and the game takes it in its own layout. It runs wholly on the game's thread, when the game asks
#include "ps2/movie.h"

namespace Ps2::Movie
{
bool Player::Entry(const Info* movie, std::string& why)
{
    if (!Decoder::Available())
    {
        why = "this build has no AV1 decoder";
        return false;
    }
    // The game's movie code uploads whole 16 x 16 blocks, and treats a 480 line picture specially (two spare blocks a
    // column, in the decompiled point_movie_upload_at_frame): neither disc has one, so it is refused rather than guessed at
    if (movie->width % 16 != 0 || movie->height % 16 != 0 || movie->height == 480)
    {
        why = movie->path + " is " + std::to_string(movie->width) + " x " + std::to_string(movie->height) +
              ": not a size the game's movie drawing takes";
        return false;
    }
    // Opened once now, so a file that is missing or of the wrong kind is found before the disc's movie is given up
    IvfReader check;
    if (!check.Open(*movie, why))
    {
        return false;
    }
    m_schedule.Entry(movie);
    m_active = true;
    return true;
}

void Player::Stop()
{
    m_schedule.Reset();
    m_reader.Close();
    m_active = false;
    m_failed = false;
    m_openPlay = 0;
    m_decoded = 0;
    m_shown = 0;
    m_given = false;
    m_error.clear();
}

bool Player::TakeFrame(uint8_t* out, size_t room, FrameInfo& info)
{
    const Info* movie = m_schedule.Movie();
    if (m_failed || movie == nullptr)
    {
        return false;
    }
    // A new play of a movie (the next of the list, or the same one again in a loop): its file from the start, with a
    // decoder that remembers nothing
    if (m_openPlay != m_schedule.Plays())
    {
        if (!m_reader.Open(*movie, m_error) || !m_decoder.Open(m_error))
        {
            m_failed = true;
            return false;
        }
        m_openPlay = m_schedule.Plays();
        m_decoded = 0;
        m_given = false;
    }
    const uint32_t due = m_schedule.Frame();
    if (m_given && m_givenFrame == due)
    {
        // The game already has this picture: it stays on screen
        return false;
    }
    // Every picture up to the due one is decoded (each is predicted from the ones before); when the game fell behind, the
    // ones in between are never shown, as Sofdec drops pictures it is late for
    while (m_decoded <= due)
    {
        if (!m_reader.Next(m_frameBytes, m_error))
        {
            if (m_error.empty())
            {
                m_error = movie->path + " has fewer pictures than the list says";
            }
            m_failed = true;
            return false;
        }
        if (!m_decoder.Decode(m_frameBytes, m_picture, m_error))
        {
            m_failed = true;
            return false;
        }
        m_decoded++;
    }
    if (m_picture.width != movie->width || m_picture.height != movie->height || MacroblockBytes(movie->width, movie->height) > room)
    {
        m_error = movie->path + " decoded to a picture of another size than the list says";
        m_failed = true;
        return false;
    }
    WriteMacroblocks(m_picture, out);
    m_given = true;
    m_givenFrame = due;
    info.width = movie->width;
    info.height = movie->height;
    info.number = m_shown++;
    return true;
}
}
