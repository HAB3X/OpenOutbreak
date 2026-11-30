// VU1's and VU0's translated programs a game would give, none: for the runtime's tests, which run without a game
#include "ee/vu1jit.h"

namespace Ee::Vu1Jit
{
const Signature g_Signatures[1] = {};
const u32 g_SignatureCount = 0;
const Program g_Programs[1] = {};
const u32 g_ProgramCount = 0;
const Signature g_SignaturesVu0[1] = {};
const u32 g_SignatureCountVu0 = 0;
const Program g_ProgramsVu0[1] = {};
const u32 g_ProgramCountVu0 = 0;
// (no translated programs to have left the sticky status bits out: kept, as the interpreter keeps them)
const bool g_StickyKept = true;
const bool g_StickyKeptVu0 = true;
}
