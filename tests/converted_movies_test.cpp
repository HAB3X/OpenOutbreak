// Converted movies (ps2/movie.h): the folder's list and the fall back to the disc, the picture schedule against Sofdec's rules,
// the IVF reader, the game's macroblock layout, and the player decoding a real AV1 file. No disc and no game needed.
//
// The test movie, tests/fixtures/movies/blocks.ivf, is made from nothing but a formula (no game data): 64 x 64, 10 pictures at
// 29.97 a second, each 16 x 16 block one flat grey of brightness 40 + 8 x (4 x column + row) + 6 x picture number.
//   ffmpeg -f lavfi -i "color=black:s=64x64:r=30000/1001,format=yuv420p,geq=lum='40+8*(floor(X/16)*4+floor(Y/16))+6*N':cb=128:cr=128"
//          -frames:v 10 -fps_mode passthrough -c:v libsvtav1 -crf 8 -preset 8 -pix_fmt yuv420p -g 300 -f ivf blocks.ivf
#include "ps2/movie.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace Ps2::Movie;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

namespace
{
const std::string Fixtures = MOVIE_FIXTURES;
constexpr uint32_t Side = 64, Blocks = 4, Pictures = 10;

// The test movie as a list line would give it
Info BlocksMovie()
{
    Info movie;
    movie.lsn = 1000;
    movie.sectors = 20;
    movie.frames = Pictures;
    movie.fpsNum = 30000;
    movie.fpsDen = 1001;
    movie.width = movie.height = Side;
    movie.path = Fixtures + "/blocks.ivf";
    return movie;
}

// A scratch folder that is removed when the test ends
struct Scratch
{
    fs::path folder = fs::temp_directory_path() / ("converted_movies_test_" + std::to_string(std::rand()));
    Scratch() { fs::create_directories(folder); }
    ~Scratch() { fs::remove_all(folder); }
};

void Write(const fs::path& path, const std::string& bytes)
{
    std::ofstream(path, std::ios::binary) << bytes;
}

std::string Read(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

// The grey the IPU's conversion makes of a brightness (colour.cpp's arithmetic with no colour: all three the same)
int Grey(int brightness) { return (((0x95 * (brightness - 16)) >> 6) + 1) >> 1; }

// ------------------------------------------------------------------------------------------------------------- the list
void TestLibrary()
{
    Scratch scratch;
    const std::string folder = scratch.folder.string();
    fs::copy_file(Fixtures + "/blocks.ivf", scratch.folder / "1000_blocks.ivf");
    const std::string good = std::string(ListHeader) + "\n# a comment\n1000 20 10 30000 1001 64 64 1000_blocks.ivf\n"
                                                       "2000 30 5 30000 1001 64 64 gone.ivf\n";
    Library library;
    std::string why;

    // No list at all: the usual case, with a reason
    CHECK(!library.Open(folder, why) && !why.empty());
    CHECK(library.Count() == 0);

    Write(scratch.folder / "movies.txt", good);
    CHECK(library.Open(folder, why));
    CHECK(library.Count() == 2);

    // Found by its disc sector and length
    const Info* movie = library.Find(1000, 20, why);
    CHECK(movie != nullptr);
    CHECK(movie != nullptr && movie->frames == 10 && movie->fpsNum == 30000 && movie->fpsDen == 1001 && movie->width == 64);
    CHECK(movie != nullptr && movie->path == folder + "/1000_blocks.ivf");

    // The three ways a movie falls back to the disc, each with its own reason
    why.clear();
    CHECK(library.Find(1234, 20, why) == nullptr && why.find("no converted movie") != std::string::npos);
    why.clear();
    CHECK(library.Find(1000, 21, why) == nullptr && why.find("another disc") != std::string::npos);
    why.clear();
    CHECK(library.Find(2000, 30, why) == nullptr && why.find("can't be opened") != std::string::npos);

    // A list that is not ours, and lists with a line that can't be trusted, are refused whole
    const std::string head = std::string(ListHeader) + "\n";
    CHECK(!library.Parse("some other file\n1000 20 10 30000 1001 64 64 a.ivf\n", folder, why));
    CHECK(!library.Parse("openoutbreak-movies 2\n", folder, why));
    CHECK(!library.Parse(head + "1000 20 10 30000 1001 64\n", folder, why));               // a field missing
    CHECK(!library.Parse(head + "1000 20 10 0 1001 64 64 a.ivf\n", folder, why));           // a rate of 0 would divide by zero
    CHECK(!library.Parse(head + "1000 20 0 30000 1001 64 64 a.ivf\n", folder, why));        // no pictures
    CHECK(!library.Parse(head + "1000 20 10 30000 1001 64 64 ../a.ivf\n", folder, why));    // a file outside the folder
    CHECK(!library.Parse(head + "x 20 10 30000 1001 64 64 a.ivf\n", folder, why));          // not a number
    CHECK(library.Count() == 0);                                                              // nothing kept of a refused list
    CHECK(library.Parse(head, folder, why) && library.Count() == 0);                         // an empty list is a list
}

// --------------------------------------------------------------------------------------------------------- the schedule
// Blanks passed until the schedule's state is no longer `from` (at most `limit`)
uint32_t BlanksWhile(Schedule& schedule, State from, uint32_t limit = 100000)
{
    uint32_t blanks = 0;
    while (schedule.Now() == from && blanks < limit)
    {
        schedule.Blank();
        blanks++;
    }
    return blanks;
}

void TestSchedule()
{
    Info a = BlocksMovie();
    Info b = BlocksMovie();
    b.frames = 4;

    // One movie, released: preparing, then each picture for two blanks, then ended
    {
        Schedule s;
        CHECK(s.Now() == State::Stopped && s.Movie() == nullptr);
        s.Entry(&a);
        CHECK(s.Now() == State::Stopped);                       // queued is not started
        s.Start();
        s.Release();
        CHECK(s.Now() == State::Preparing && s.Movie() == nullptr);
        CHECK(BlanksWhile(s, State::Preparing) == Schedule::PrepareBlanks);
        CHECK(s.Now() == State::Playing && s.Movie() == &a && s.Frame() == 0 && s.Plays() == 1);
        for (uint32_t blank = 1; blank < 2 * Pictures; blank++)
        {
            s.Blank();
            CHECK(s.Now() == State::Playing && s.Frame() == blank / 2);
        }
        s.Blank();                                              // the last picture's two blanks are over
        CHECK(s.Now() == State::Ended && s.Movie() == nullptr);
        s.Blank();
        CHECK(s.Now() == State::Ended);
    }
    // Not released: after the last picture it waits (still "playing", nothing new due) until a movie comes or it is released
    {
        Schedule s;
        s.Entry(&b);
        s.Start();
        BlanksWhile(s, State::Preparing);
        for (uint32_t i = 0; i < 2 * b.frames + 50; i++)
        {
            s.Blank();
        }
        CHECK(s.Now() == State::Playing && s.Movie() == nullptr && s.Frame() == b.frames - 1);
        s.Entry(&a);
        CHECK(s.Movie() == &a && s.Frame() == 0 && s.Plays() == 2);
        s.Blank();
        s.Blank();
        CHECK(s.Frame() == 1);
    }
    {
        Schedule s;
        s.Entry(&b);
        s.Start();
        BlanksWhile(s, State::Preparing);
        for (uint32_t i = 0; i < 2 * b.frames; i++)
        {
            s.Blank();
        }
        CHECK(s.Now() == State::Playing);                       // waiting
        s.Release();
        s.Blank();
        CHECK(s.Now() == State::Ended);                         // a release while waiting ends it
    }
    // Two movies join with no gap, and the list's length is the sum
    {
        Schedule s;
        s.Entry(&b);
        s.Entry(&a);
        s.Start();
        s.Release();
        BlanksWhile(s, State::Preparing);
        for (uint32_t i = 0; i < 2 * b.frames - 1; i++)
        {
            s.Blank();
        }
        CHECK(s.Movie() == &b && s.Frame() == b.frames - 1);
        s.Blank();
        CHECK(s.Movie() == &a && s.Frame() == 0 && s.Plays() == 2);
        CHECK(BlanksWhile(s, State::Playing) == 2 * a.frames);
        CHECK(s.Now() == State::Ended);
    }
    // The loop flag: a finished movie goes back on the end, so two movies alternate and it never ends, even released
    {
        Schedule s;
        s.Entry(&b);
        s.Entry(&a);
        s.SetLoop(true);
        s.Start();
        BlanksWhile(s, State::Preparing);
        const Info* expected[] = {&b, &a, &b, &a, &b};
        for (uint32_t play = 0; play < 5; play++)
        {
            CHECK(s.Movie() == expected[play] && s.Frame() == 0 && s.Plays() == play + 1);
            for (uint32_t i = 0; i < 2 * expected[play]->frames; i++)
            {
                s.Blank();
            }
        }
        CHECK(s.Now() == State::Playing);
        // Loop off and released (CRI's mwPlyReleaseLp): the queue plays out and ends
        s.SetLoop(false);
        s.Release();
        CHECK(BlanksWhile(s, State::Playing) == 2 * a.frames + 2 * b.frames);
        CHECK(s.Now() == State::Ended);
    }
    // A pause holds the picture
    {
        Schedule s;
        s.Entry(&a);
        s.Start();
        BlanksWhile(s, State::Preparing);
        s.Blank();
        s.Blank();
        s.Blank();
        CHECK(s.Frame() == 1);
        s.Pause(true);
        for (int i = 0; i < 40; i++)
        {
            s.Blank();
        }
        CHECK(s.Now() == State::Playing && s.Frame() == 1);
        s.Pause(false);
        s.Blank();
        CHECK(s.Frame() == 2);
    }
    // Another picture rate: 25 a second on the 59.94 Hz screen. Picture n is due once n / 25 seconds have passed, and the
    // whole movie lasts the first blank at or after frames / 25 seconds
    {
        Info pal = BlocksMovie();
        pal.fpsNum = 25;
        pal.fpsDen = 1;
        pal.frames = 50;
        Schedule s;
        s.Entry(&pal);
        s.Start();
        s.Release();
        BlanksWhile(s, State::Preparing);
        uint32_t blanks = 0, last = 0;
        while (s.Now() == State::Playing)
        {
            const double seconds = blanks * 1001.0 / 60000.0;
            CHECK(s.Frame() == static_cast<uint32_t>(seconds * 25.0 + 1e-9));
            CHECK(s.Frame() >= last);
            last = s.Frame();
            s.Blank();
            blanks++;
        }
        CHECK(blanks == 120);                                   // 2 seconds = 119.88 blanks, so 120
    }
    // A start with nothing queued shows nothing and waits; Reset forgets everything
    {
        Schedule s;
        s.Start();
        BlanksWhile(s, State::Preparing);
        CHECK(s.Now() == State::Playing && s.Movie() == nullptr && s.Plays() == 0);
        s.Entry(&a);
        CHECK(s.Movie() == &a && s.Plays() == 1);
        s.Reset();
        CHECK(s.Now() == State::Stopped && s.Movie() == nullptr && s.Plays() == 0);
    }
}

// ----------------------------------------------------------------------------------------------------------- IVF files
void TestIvf()
{
    Scratch scratch;
    const Info movie = BlocksMovie();
    std::string why;
    {
        IvfReader reader;
        CHECK(reader.Open(movie, why));
        std::vector<uint8_t> frame;
        uint32_t frames = 0;
        while (reader.Next(frame, why))
        {
            CHECK(!frame.empty());
            frames++;
        }
        CHECK(frames == Pictures && why.empty());               // the clean end is not an error
        reader.Rewind();
        CHECK(reader.Next(frame, why));
    }
    // What can be wrong with a file, each refused with a reason
    const std::string whole = Read(movie.path);
    auto refused = [&](const std::string& bytes, Info as) {
        as.path = (scratch.folder / "bad.ivf").string();
        Write(as.path, bytes);
        IvfReader reader;
        why.clear();
        return !reader.Open(as, why) && !why.empty();
    };
    CHECK(refused("not a movie at all, just some text that is long enough", movie));
    CHECK(refused(whole.substr(0, 20), movie));                 // the header cut short
    std::string otherCodec = whole;
    otherCodec.replace(8, 4, "VP90");
    CHECK(refused(otherCodec, movie));
    Info otherSize = movie;
    otherSize.width = 128;
    CHECK(refused(whole, otherSize));
    Info missing = movie;
    missing.path = (scratch.folder / "missing.ivf").string();
    {
        IvfReader reader;
        CHECK(!reader.Open(missing, why));
    }
    // A file cut in the middle of a frame: the frames before it read, then an error (not a clean end)
    {
        Info cut = movie;
        cut.path = (scratch.folder / "cut.ivf").string();
        Write(cut.path, whole.substr(0, whole.size() - 5));
        IvfReader reader;
        CHECK(reader.Open(cut, why));
        std::vector<uint8_t> frame;
        uint32_t frames = 0;
        why.clear();
        while (reader.Next(frame, why))
        {
            frames++;
        }
        CHECK(frames == Pictures - 1 && !why.empty());
    }
}

// ----------------------------------------------------------------------------------------------------- the game's layout
void TestMacroblocks()
{
    // 48 x 32: three columns of two blocks, each block its own brightness, with colour in one block
    Picture picture;
    picture.width = 48;
    picture.height = 32;
    picture.y.resize(48 * 32);
    picture.cb.assign(24 * 16, 128);
    picture.cr.assign(24 * 16, 128);
    auto brightness = [](uint32_t column, uint32_t row) { return 30 + 20 * (column * 2 + row); };
    for (uint32_t y = 0; y < 32; y++)
    {
        for (uint32_t x = 0; x < 48; x++)
        {
            picture.y[y * 48 + x] = static_cast<uint8_t>(brightness(x / 16, y / 16));
        }
    }
    // Block (column 2, row 0) is strongly red: its colour samples are rows 0-7, columns 16-23 of the colour planes
    for (uint32_t y = 0; y < 8; y++)
    {
        for (uint32_t x = 16; x < 24; x++)
        {
            picture.cr[y * 24 + x] = 240;
        }
    }
    CHECK(MacroblockBytes(48, 32) == 6 * 1024);
    std::vector<uint8_t> out(MacroblockBytes(48, 32) + 16, 0xEE);
    WriteMacroblocks(picture, out.data());
    CHECK(out[6 * 1024] == 0xEE);                               // nothing written past the picture
    for (uint32_t column = 0; column < 3; column++)
    {
        for (uint32_t row = 0; row < 2; row++)
        {
            // Column by column: the block's place is column x rows + row (the game's point_movie_upload_at_frame)
            const uint8_t* block = out.data() + (column * 2 + row) * 1024;
            const int grey = Grey(brightness(column, row));
            const bool red = column == 2 && row == 0;
            for (uint32_t pixel = 0; pixel < 256; pixel += 51)
            {
                const uint8_t* p = block + pixel * 4;
                if (red)
                {
                    CHECK(p[0] == 255 && p[1] < grey && p[2] == grey);
                }
                else
                {
                    CHECK(p[0] == grey && p[1] == grey && p[2] == grey);
                }
                CHECK(p[3] == 0x80);                            // opaque, as the IPU makes it
            }
        }
    }
}

// ------------------------------------------------------------------------------------------------------------ the player
// Whether the picture in `out` is the test movie's picture `number`: every block within a few steps of its grey (the file is
// lossy, so not to the last step)
bool IsPicture(const std::vector<uint8_t>& out, uint32_t number)
{
    for (uint32_t column = 0; column < Blocks; column++)
    {
        for (uint32_t row = 0; row < Blocks; row++)
        {
            const int grey = Grey(40 + 8 * static_cast<int>(column * Blocks + row) + 6 * static_cast<int>(number));
            // A pixel well inside the block (edges may be touched by the next block's value)
            const uint8_t* p = out.data() + (column * Blocks + row) * 1024 + (8 * 16 + 8) * 4;
            for (int channel = 0; channel < 3; channel++)
            {
                if (std::abs(p[channel] - grey) > 3)
                {
                    return false;
                }
            }
        }
    }
    return true;
}

void Blanks(Player& player, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
    {
        player.Blank();
    }
}

void TestPlayer()
{
    const Info movie = BlocksMovie();
    std::string why;
    if (!Decoder::Available())
    {
        // A build without the decoder: every movie is refused, so every movie plays from the disc
        Player player;
        CHECK(!player.Entry(&movie, why) && !why.empty() && !player.Active());
        std::printf("converted_movies: this build has no AV1 decoder; the decoding checks did not run\n");
        return;
    }
    std::vector<uint8_t> out(MacroblockBytes(Side, Side));
    FrameInfo info;

    // Played through once at the game's pace: each picture once, in order, each the right one
    {
        Player player;
        CHECK(!player.Active() && player.Now() == State::Stopped);
        CHECK(player.Entry(&movie, why));
        CHECK(player.Active());
        CHECK(!player.TakeFrame(out.data(), out.size(), info));     // not started: no picture
        player.Start();
        player.Release();
        CHECK(player.Now() == State::Preparing);
        CHECK(!player.TakeFrame(out.data(), out.size(), info));
        Blanks(player, Schedule::PrepareBlanks);
        for (uint32_t picture = 0; picture < Pictures; picture++)
        {
            CHECK(player.Now() == State::Playing);
            CHECK(player.TakeFrame(out.data(), out.size(), info));
            CHECK(info.width == Side && info.height == Side && info.number == picture);
            CHECK(IsPicture(out, picture));
            CHECK(!IsPicture(out, picture + 2));                    // (the check can tell pictures apart)
            CHECK(!player.TakeFrame(out.data(), out.size(), info)); // the same picture is not given twice
            player.Blank();
            CHECK(!player.TakeFrame(out.data(), out.size(), info)); // each stays two blanks
            player.Blank();
        }
        CHECK(player.Now() == State::Ended);
        CHECK(!player.TakeFrame(out.data(), out.size(), info));
        player.Stop();
        CHECK(!player.Active() && player.Now() == State::Stopped);
    }
    // A game that fell behind gets the picture that is due now, not the one it missed
    {
        Player player;
        CHECK(player.Entry(&movie, why));
        player.Start();
        Blanks(player, Schedule::PrepareBlanks + 7);                // 7 blanks in: picture 3 is due
        CHECK(player.TakeFrame(out.data(), out.size(), info));
        CHECK(IsPicture(out, 3) && info.number == 0);               // the first picture this game was given
    }
    // A loop: after the last picture the first comes again, decoded afresh
    {
        Player player;
        CHECK(player.Entry(&movie, why));
        player.SetLoop(true);
        player.Start();
        Blanks(player, Schedule::PrepareBlanks + 2 * (Pictures - 1));
        CHECK(player.TakeFrame(out.data(), out.size(), info) && IsPicture(out, Pictures - 1));
        Blanks(player, 2);
        CHECK(player.Now() == State::Playing);
        CHECK(player.TakeFrame(out.data(), out.size(), info) && IsPicture(out, 0));
        Blanks(player, 4);
        CHECK(player.TakeFrame(out.data(), out.size(), info) && IsPicture(out, 2));
    }
    // Falling back before anything is queued: a missing file, a size the game's drawing can't take
    {
        Player player;
        Info missing = movie;
        missing.path = Fixtures + "/not_there.ivf";
        CHECK(!player.Entry(&missing, why) && !why.empty() && !player.Active());
        Info tall = movie;
        tall.height = 480;
        why.clear();
        CHECK(!player.Entry(&tall, why) && why.find("not a size") != std::string::npos && !player.Active());
        Info ragged = movie;
        ragged.width = 70;
        why.clear();
        CHECK(!player.Entry(&ragged, why) && why.find("not a size") != std::string::npos && !player.Active());
    }
    // A file that turns out shorter than the list says: the pictures it has play, then the Error state (the game ends the
    // movie, as it does for Sofdec's errors), with the reason kept
    {
        Scratch scratch;
        Info cut = movie;
        cut.path = (scratch.folder / "cut.ivf").string();
        const std::string whole = Read(movie.path);
        Write(cut.path, whole.substr(0, whole.size() - 5));
        Player player;
        CHECK(player.Entry(&cut, why));
        player.Start();
        Blanks(player, Schedule::PrepareBlanks);
        CHECK(player.TakeFrame(out.data(), out.size(), info) && IsPicture(out, 0));
        Blanks(player, 2 * (Pictures - 1));
        CHECK(!player.TakeFrame(out.data(), out.size(), info));
        CHECK(player.Now() == State::Error && !player.LastError().empty());
        player.Stop();
        CHECK(player.Now() == State::Stopped && player.LastError().empty());
    }
    // Too little room for the picture is an error, not a write past the end
    {
        Player player;
        CHECK(player.Entry(&movie, why));
        player.Start();
        Blanks(player, Schedule::PrepareBlanks);
        CHECK(!player.TakeFrame(out.data(), out.size() - 1, info));
        CHECK(player.Now() == State::Error);
    }
}
}

int main()
{
    TestLibrary();
    TestSchedule();
    TestIvf();
    TestMacroblocks();
    TestPlayer();
    if (g_failures != 0)
    {
        std::printf("converted_movies: %d checks failed\n", g_failures);
        return 1;
    }
    std::printf("converted_movies: all checks passed\n");
    return 0;
}
