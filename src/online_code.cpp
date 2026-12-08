// Room codes (online_code.h)
#include "online_code.h"

#include <cctype>
#include <cstdint>
#include <cstdio>

namespace Online
{
namespace
{
const char Alphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   // 32 characters

// A typed character as its value in the alphabet, or -1
int Value(char ch)
{
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    if (ch == 'O')
    {
        ch = '0';
    }
    else if (ch == 'I' || ch == 'L')
    {
        ch = '1';
    }
    for (int n = 0; n < 32; n++)
    {
        if (Alphabet[n] == ch)
        {
            return n;
        }
    }
    return -1;
}

// The characters of a typed text that count (spaces and dashes are for reading)
std::string Squeeze(const std::string& text)
{
    std::string out;
    for (const char ch : text)
    {
        if (ch != ' ' && ch != '-' && ch != '\t')
        {
            out += ch;
        }
    }
    return out;
}

// The check: the values weighted by their places, mod 32
int Check(const int values[10])
{
    int sum = 7;
    for (int n = 0; n < 10; n++)
    {
        sum += values[n] * (n + 3);
    }
    return sum % 32;
}
}

std::string MakeRoomCode(const std::string& ipv4, int port)
{
    unsigned a = 0, b = 0, c = 0, d = 0;
    char extra = 0;
    if (std::sscanf(ipv4.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 || d > 255 || port < 1 || port > 65535)
    {
        return {};
    }
    const uint64_t bits = (static_cast<uint64_t>(a) << 40) | (static_cast<uint64_t>(b) << 32) | (static_cast<uint64_t>(c) << 24) | (static_cast<uint64_t>(d) << 16) |
                          static_cast<uint64_t>(port);
    int values[10];
    for (int n = 0; n < 10; n++)
    {
        values[n] = static_cast<int>((bits >> (5 * (9 - n))) & 31);   // the top bits first; 50 bits, the top two are always 0
    }
    std::string code;
    for (int n = 0; n < 10; n++)
    {
        code += Alphabet[values[n]];
        if (n == 4)
        {
            code += '-';
        }
    }
    code += '-';
    code += Alphabet[Check(values)];
    return code;
}

bool LooksLikeRoomCode(const std::string& text)
{
    const std::string s = Squeeze(text);
    if (s.size() != 11)
    {
        return false;
    }
    for (const char ch : s)
    {
        if (Value(ch) < 0)
        {
            return false;
        }
    }
    return true;
}

bool ParseRoomCode(const std::string& text, std::string& ipv4, int& port, std::string& problem)
{
    const std::string s = Squeeze(text);
    if (s.size() != 11)
    {
        problem = "A room code has 11 letters and digits";
        return false;
    }
    int values[11];
    for (int n = 0; n < 11; n++)
    {
        values[n] = Value(s[static_cast<size_t>(n)]);
        if (values[n] < 0)
        {
            problem = "That is not a room code";
            return false;
        }
    }
    if (values[10] != Check(values))
    {
        problem = "That code is mistyped: check it letter by letter";
        return false;
    }
    uint64_t bits = 0;
    for (int n = 0; n < 10; n++)
    {
        bits = (bits << 5) | static_cast<uint64_t>(values[n]);
    }
    port = static_cast<int>(bits & 0xFFFF);
    char text4[32];
    std::snprintf(text4, sizeof text4, "%u.%u.%u.%u", static_cast<unsigned>((bits >> 40) & 255), static_cast<unsigned>((bits >> 32) & 255),
                  static_cast<unsigned>((bits >> 24) & 255), static_cast<unsigned>((bits >> 16) & 255));
    ipv4 = text4;
    if (port == 0 || bits >> 48 != 0)
    {
        problem = "That is not a room code";
        return false;
    }
    return true;
}
}
