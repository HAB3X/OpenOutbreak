// Room codes: a short text a friend can type or paste that holds the host's address and port, so no one has to read out four numbers and a port. It is the
// IPv4 address and the port (48 bits) in 10 letters and digits (no I, L, O or U, so none can be mistaken for another) and a check character, written in
// groups: "ABCDE-FGHJK-M". Typed any way (small letters, spaces, no dashes, O for 0, I or L for 1) it is read the same.
#pragma once

#include <string>

namespace Online
{
// The code for a dotted IPv4 address and a port; empty text when the address is not one (a name cannot be put in a code)
std::string MakeRoomCode(const std::string& ipv4, int port);
// The address and port in a typed code; false (with `problem` in words) for a text that is not a code or whose check fails
bool ParseRoomCode(const std::string& text, std::string& ipv4, int& port, std::string& problem);
// Whether the text could be a room code at all (11 characters of the code's alphabet once spaces and dashes are taken out)
bool LooksLikeRoomCode(const std::string& text);
}
