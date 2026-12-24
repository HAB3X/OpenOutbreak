// AV1 decoding (ps2/movie.h Decoder) with dav1d, the open decoder (BSD licence). PS2_MOVIE_DAV1D is set by the build when
// the library was found; without it the class is there but never available, and movies play from the disc
#include "ps2/movie.h"

#ifdef PS2_MOVIE_DAV1D
#include <dav1d/dav1d.h>

#include <cerrno>
#include <cstring>
#endif

namespace Ps2::Movie
{
#ifdef PS2_MOVIE_DAV1D
struct Decoder::Impl
{
    Dav1dContext* context = nullptr;
    ~Impl()
    {
        if (context != nullptr)
        {
            dav1d_close(&context);
        }
    }
};

Decoder::Decoder() : m_impl(new Impl) {}
Decoder::~Decoder() = default;
bool Decoder::Available() { return true; }

bool Decoder::Open(std::string& why)
{
    // A fresh decoder for each file: nothing of the last movie's pictures is left to predict from
    m_impl.reset(new Impl);
    Dav1dSettings settings;
    dav1d_default_settings(&settings);
    // Each frame's picture comes back from the same call (no pictures held back for speed): the schedule needs picture N
    // when it asks for it. The movies are small (512 x 448 at most), so two threads decode far faster than they play
    settings.n_threads = 2;
    settings.max_frame_delay = 1;
    if (dav1d_open(&m_impl->context, &settings) != 0)
    {
        why = "the AV1 decoder did not start";
        return false;
    }
    return true;
}

bool Decoder::Decode(const std::vector<uint8_t>& frame, Picture& out, std::string& why)
{
    Dav1dData data = {};
    uint8_t* bytes = dav1d_data_create(&data, frame.size());
    if (bytes == nullptr)
    {
        why = "no memory for a movie frame";
        return false;
    }
    std::memcpy(bytes, frame.data(), frame.size());
    Dav1dPicture picture = {};
    // dav1d takes the data in one or more goes and gives the picture when it has it
    while (true)
    {
        if (data.sz != 0)
        {
            const int sent = dav1d_send_data(m_impl->context, &data);
            if (sent < 0 && sent != DAV1D_ERR(EAGAIN))
            {
                dav1d_data_unref(&data);
                why = "a movie frame is not valid AV1";
                return false;
            }
        }
        const int got = dav1d_get_picture(m_impl->context, &picture);
        if (got == 0)
        {
            break;
        }
        if (got != DAV1D_ERR(EAGAIN) || data.sz == 0)
        {
            dav1d_data_unref(&data);
            why = "a movie frame gave no picture";
            return false;
        }
    }
    dav1d_data_unref(&data);
    const bool usable = picture.p.bpc == 8 && picture.p.layout == DAV1D_PIXEL_LAYOUT_I420;
    if (usable)
    {
        // Copied row by row: the decoder's rows are longer than the picture (padding after each)
        const uint32_t width = static_cast<uint32_t>(picture.p.w), height = static_cast<uint32_t>(picture.p.h);
        out.width = width;
        out.height = height;
        out.y.resize(static_cast<size_t>(width) * height);
        out.cb.resize(static_cast<size_t>(width / 2) * (height / 2));
        out.cr.resize(out.cb.size());
        const uint8_t* y = static_cast<const uint8_t*>(picture.data[0]);
        const uint8_t* cb = static_cast<const uint8_t*>(picture.data[1]);
        const uint8_t* cr = static_cast<const uint8_t*>(picture.data[2]);
        for (uint32_t row = 0; row < height; row++)
        {
            std::memcpy(out.y.data() + static_cast<size_t>(row) * width, y + row * picture.stride[0], width);
        }
        for (uint32_t row = 0; row < height / 2; row++)
        {
            std::memcpy(out.cb.data() + static_cast<size_t>(row) * (width / 2), cb + row * picture.stride[1], width / 2);
            std::memcpy(out.cr.data() + static_cast<size_t>(row) * (width / 2), cr + row * picture.stride[1], width / 2);
        }
    }
    else
    {
        why = "the movie is not 8 bit 4:2:0 video (convert it again with tools/convert_movies.py)";
    }
    dav1d_picture_unref(&picture);
    return usable;
}
#else
struct Decoder::Impl
{
};
Decoder::Decoder() = default;
Decoder::~Decoder() = default;
bool Decoder::Available() { return false; }
bool Decoder::Open(std::string& why)
{
    why = "this build has no AV1 decoder";
    return false;
}
bool Decoder::Decode(const std::vector<uint8_t>&, Picture&, std::string& why)
{
    why = "this build has no AV1 decoder";
    return false;
}
#endif
}
