// The lobby protocol's wire format (lobby_wire.h)
#include "lobby_wire.h"

#include <cstdio>
#include <sys/time.h>
#include <ctime>

namespace Lobby
{
Bytes Encode(const Frame& frame)
{
    Bytes out;
    out.reserve(HeaderBytes + frame.payload.size());
    Put8(out, frame.who);
    Put8(out, frame.kind);
    Put16(out, frame.cmd);
    Put16(out, static_cast<unsigned>(frame.payload.size()));
    Put16(out, frame.id);
    Put8(out, frame.error ? 0xFF : 0);
    Put8(out, 0xFF);
    Put8(out, 0xFF);
    Put8(out, 0xFF);
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());
    return out;
}

bool Take(Bytes& stream, Frame& out, bool& bad)
{
    bad = false;
    if (stream.size() < HeaderBytes)
    {
        return false;
    }
    const unsigned who = stream[0];
    if (who != FromServer && who != FromClient && who != FromGameServer && who != FromGameClient)
    {
        bad = true;
        return false;
    }
    const size_t length = Get16(stream, 4);
    if (stream.size() < HeaderBytes + length)
    {
        return false;
    }
    out.who = static_cast<uint8_t>(who);
    out.kind = stream[1];
    out.cmd = static_cast<uint16_t>(Get16(stream, 2));
    out.id = static_cast<uint16_t>(Get16(stream, 6));
    out.error = stream[8] != 0;
    out.payload.assign(stream.begin() + HeaderBytes, stream.begin() + HeaderBytes + static_cast<long>(length));
    stream.erase(stream.begin(), stream.begin() + HeaderBytes + static_cast<long>(length));
    return true;
}

// The key for byte `i` of a text, from the low byte `p` of the frame's id: all arithmetic is in bytes
static uint8_t Key(unsigned i, unsigned p)
{
    static const uint8_t fixed[8] = {21, 23, 10, 17, 23, 19, 6, 13};
    static const uint8_t masks[8] = {0x33, 0x30, 0x3C, 0x34, 0x2D, 0x30, 0x3C, 0x34};
    const unsigned low = i & 7u;
    return static_cast<uint8_t>(fixed[low] - (i & 0xF8u) - p + ((p - 9u + i) & masks[low]) * 2u);
}

void Scramble(uint8_t* data, size_t size, uint16_t id)
{
    for (size_t i = 0; i < size; i++)
    {
        data[i] = static_cast<uint8_t>(data[i] ^ Key(static_cast<unsigned>(i & 0xFF), id & 0xFFu));
    }
}

std::string Unpack(const Bytes& payload, size_t offset, uint16_t id, int& used)
{
    used = -1;
    if (payload.size() < offset + 4)
    {
        return {};
    }
    const size_t counted = Get16(payload, offset);
    if (counted < 2 || payload.size() < offset + 2 + counted)
    {
        return {};
    }
    const size_t length = counted - 2;
    Bytes text(payload.begin() + static_cast<long>(offset + 4), payload.begin() + static_cast<long>(offset + 4 + length));
    Scramble(text.data(), text.size(), id);
    used = static_cast<int>(2 + counted);
    return std::string(text.begin(), text.end());
}

Bytes Pack(const std::string& text, uint16_t id)
{
    Bytes out;
    Put16(out, static_cast<unsigned>(text.size() + 2));
    Put16(out, 0);
    Bytes body(text.begin(), text.end());
    Scramble(body.data(), body.size(), id);
    PutBytes(out, body);
    return out;
}

void Put8(Bytes& out, unsigned v) { out.push_back(static_cast<uint8_t>(v)); }

void Put16(Bytes& out, unsigned v)
{
    out.push_back(static_cast<uint8_t>(v >> 8));
    out.push_back(static_cast<uint8_t>(v));
}

void Put32(Bytes& out, uint32_t v)
{
    Put16(out, v >> 16);
    Put16(out, v & 0xFFFFu);
}

void PutText16(Bytes& out, const std::string& text)
{
    Put16(out, static_cast<unsigned>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
}

void PutBytes(Bytes& out, const Bytes& data) { out.insert(out.end(), data.begin(), data.end()); }

unsigned Get16(const Bytes& in, size_t at) { return (static_cast<unsigned>(in[at]) << 8) | in[at + 1]; }

std::string DecodeSession(const uint8_t* digits, unsigned id)
{
    auto group = [&](int at) {
        int value = 0;
        for (int n = 0; n < 5; n++)
        {
            value = value * 10 + (digits[at + n] - 0x30);
        }
        return value - static_cast<int>(id);
    };
    char text[32];
    std::snprintf(text, sizeof text, "%04d%04d", group(0), group(5));
    return text;
}

std::string TimeOfDay()
{
    timeval now;
    gettimeofday(&now, nullptr);
    const time_t seconds = now.tv_sec;   // (MinGW has no localtime_r, and its tv_sec is a long: the portable call)
    const tm local = *localtime(&seconds);
    char text[32];
    std::snprintf(text, sizeof text, "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min, local.tm_sec, static_cast<int>(now.tv_usec / 1000));
    return text;
}
}
