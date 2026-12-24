// Converted movies: a game's own movies (MPEG video in CRI Sofdec .sfd files on the disc) played from files the player made
// from their own disc in a modern format (AV1 video in an IVF file, tools/convert_movies.py in OpenOutbreak), in place of
// the disc's file. Nothing here knows a game: a game's own code asks the Library whether a disc file has a converted
// twin, gives the Player the list to play, tells it each vertical blank, and takes each picture in the layout the game's
// movie code already uploads (the IPU's 16 x 16 RGBA macroblocks, as Sofdec hands them over).
//
// The pieces, each usable (and tested) on its own:
//   Library   the folder's list (movies.txt): which disc file each converted movie was made from
//   IvfReader the frames of an IVF file, one compressed picture at a time
//   Schedule  which movie of the list, and which of its pictures, is due at each vertical blank (Sofdec's own rules)
//   Decoder   AV1 to a YCbCr picture (dav1d; built only when the library is there)
//   Player    the four together
#pragma once

#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace Ps2::Movie
{
// One converted movie, as its line of movies.txt gives it
struct Info
{
    uint32_t lsn = 0;      // the disc sector the original .sfd starts at: what the movie is found by
    uint32_t sectors = 0;  // the original's length in sectors (2048 bytes each), a second check that it is the same file
    uint32_t frames = 0;   // pictures in the movie
    uint32_t fpsNum = 0;   // pictures a second, as a fraction: 30000 / 1001 is 29.97
    uint32_t fpsDen = 0;
    uint32_t width = 0;    // the picture in pixels: both whole macroblocks (multiples of 16)
    uint32_t height = 0;
    std::string path;      // the converted file, with its folder
};

// The first line of every movies.txt; a list that starts otherwise is not ours (or is a later version's)
constexpr const char* ListHeader = "openoutbreak-movies 1";

// The converted movies of one folder
class Library
{
public:
    // Reads `folder`/movies.txt. False, and `why` says what is wrong, when there is no list or a line of it can't be used:
    // the game then plays every movie from the disc
    bool Open(const std::string& folder, std::string& why);
    // The same from the list's text (the folder is only put in front of each file's name)
    bool Parse(const std::string& text, const std::string& folder, std::string& why);
    // The converted movie made from the disc file at `lsn`. Null, and `why` says which case it is, when that file was never
    // converted, when the list's length for it is not `sectors` (another disc), or when the converted file has gone
    const Info* Find(uint32_t lsn, uint32_t sectors, std::string& why) const;
    size_t Count() const { return m_movies.size(); }

private:
    std::vector<Info> m_movies;
};

// An IVF file: a 32 byte header, then each frame as a 12 byte header (its size, its number) and its bytes
class IvfReader
{
public:
    ~IvfReader() { Close(); }
    // Opens the file and checks its header against what the list said. False with `why` when it can't be played
    bool Open(const Info& info, std::string& why);
    void Close();
    // The next frame's bytes into `frame`. False at the end of the file, or (with `why` set) when the file is cut short
    bool Next(std::vector<uint8_t>& frame, std::string& why);
    // Back to the first frame
    void Rewind();

private:
    std::FILE* m_file = nullptr;
};

// The decoded picture: three planes, the two colour planes half the size each way (4:2:0), 8 bits a sample
struct Picture
{
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> y, cb, cr;
};

// The bytes a width x height picture takes in the game's layout: 1024 for each 16 x 16 macroblock
size_t MacroblockBytes(uint32_t width, uint32_t height);
// The picture in the layout Sofdec gives the game (and the game's upload packet expects): 16 x 16 macroblocks of RGBA, 1024
// bytes each, column by column (every block of the left column from the top down, then the next column). The colours are
// made by the runtime's own IPU conversion, so a converted movie gets the same arithmetic as the disc's
void WriteMacroblocks(const Picture& picture, uint8_t* out);

// What the game's movie code reads as the player's state (Sofdec's numbers)
enum class State : uint8_t
{
    Stopped = 0,
    Preparing = 1,
    Playing = 2,
    Ended = 3,
    Error = 4,
};

// Which picture is due at each vertical blank. It follows Sofdec's list rules (the decompiled LSC and mwsflsc code):
//  - movies queue up and play one after the other with no gap;
//  - with the loop flag on, a movie that finishes goes back on the end of the queue;
//  - when the queue runs out, playing ends if the list was released, and otherwise waits on its last picture for more;
//  - time is the count of vertical blanks (these movies carry no sound, so Sofdec times them by the screen).
class Schedule
{
public:
    // Vertical blanks a second, as a fraction: 60000 / 1001 is the 59.94 of the NTSC screen both games run on
    static constexpr uint64_t BlankNum = 60000, BlankDen = 1001;
    // Blanks between the start and the first picture. Sofdec spends a few buffering; the exact count on the disc's files was
    // not measured (no game run yet), so this is the smallest wait that still shows the game one "preparing" frame
    static constexpr uint32_t PrepareBlanks = 2;

    void Reset();
    // A movie on the end of the queue
    void Entry(const Info* movie);
    void SetLoop(bool loop) { m_loop = loop; }
    // Starts the queue; a start while it is already running changes nothing but clears the release
    void Start();
    // No more movies will come: end after the queue's last one
    void Release() { m_released = true; }
    void Pause(bool paused) { m_paused = paused; }
    // One vertical blank of game time has passed
    void Blank();

    State Now() const { return m_state; }
    // The movie playing now (null while preparing, stopped or ended) and the number of its picture that is due
    const Info* Movie() const { return m_state == State::Playing && !m_queue.empty() ? m_queue.front() : nullptr; }
    uint32_t Frame() const { return m_frame; }
    // Counts the movies begun since Reset: it changes each time Movie() becomes a new play of a movie, a repeat included
    uint32_t Plays() const { return m_plays; }

private:
    void Settle();
    std::deque<const Info*> m_queue;
    bool m_loop = false;
    bool m_released = false;
    bool m_paused = false;
    State m_state = State::Stopped;
    uint32_t m_prepare = 0;   // blanks of preparing left
    uint64_t m_blanks = 0;    // blanks since the front movie began
    uint32_t m_frame = 0;
    uint32_t m_plays = 0;
};

// AV1 pictures out of IVF frames. Built on dav1d; without it Available() is false and Player::Start always refuses, so
// every movie plays from the disc
class Decoder
{
public:
    Decoder();
    ~Decoder();
    static bool Available();
    bool Open(std::string& why);
    // One IVF frame in, its picture out. False with `why` when the frame can't be decoded or isn't 8 bit 4:2:0
    bool Decode(const std::vector<uint8_t>& frame, Picture& out, std::string& why);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

// What the game is told about a picture it takes
struct FrameInfo
{
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t number = 0; // counts every picture shown since the start, across the list's movies
};

class Player
{
public:
    // Movies for the queue. False with `why` when the movie can't be played here (no decoder, a file that won't open): the
    // caller plays the disc's instead, and nothing is queued
    bool Entry(const Info* movie, std::string& why);
    void SetLoop(bool loop) { m_schedule.SetLoop(loop); }
    void Start() { m_schedule.Start(); }
    void Release() { m_schedule.Release(); }
    void Pause(bool paused) { m_schedule.Pause(paused); }
    void Stop();
    void Blank() { m_schedule.Blank(); }
    // Whether the player holds a list (queued or playing): the game's movie calls are ours until Stop
    bool Active() const { return m_active; }
    State Now() const { return m_failed ? State::Error : m_schedule.Now(); }
    // The picture due now, when it is one the game has not had yet: written to `out` (room for MacroblockBytes of it) in the
    // game's layout. False when the picture on screen stays. A file that fails mid-play sets the Error state (logged by the
    // caller through LastError), as Sofdec's own decoder errors do
    bool TakeFrame(uint8_t* out, size_t room, FrameInfo& info);
    const std::string& LastError() const { return m_error; }

private:
    Schedule m_schedule;
    IvfReader m_reader;
    Decoder m_decoder;
    Picture m_picture;
    std::vector<uint8_t> m_frameBytes;
    bool m_active = false;
    bool m_failed = false;
    uint32_t m_openPlay = 0;   // the Schedule::Plays() value the reader is open for (0: none)
    uint32_t m_decoded = 0;    // pictures of the open movie decoded so far
    uint32_t m_shown = 0;      // pictures given to the game since the start
    bool m_given = false;      // whether the due picture of the open movie was already given
    uint32_t m_givenFrame = 0;
    std::string m_error;
};
}
