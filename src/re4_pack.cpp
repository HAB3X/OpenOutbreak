// The RE4 pack (re4_pack.h)
#include "re4_pack.h"

#include <cstdlib>

namespace Re4Pack
{
std::filesystem::path Folder()
{
    const char* folder = std::getenv("BH_RE4_PACK");
    return folder ? std::filesystem::path(folder) : std::filesystem::path();
}
}
