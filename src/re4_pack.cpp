// The RE4 pack (re4_pack.h)
#include "re4_pack.h"

#include <cstdlib>

namespace Re4Pack
{
std::filesystem::path Folder()
{
    if (const char* folder = std::getenv("BH_RE4_PACK"))
    {
        return folder;
    }
    // The launcher's folder, where the Studio's build writes the pack (tools/bh_enemy_brains.py's pack_folder); none when it
    // hasn't been written
    const char* home = std::getenv("HOME");
    if (home == nullptr)
    {
        return {};
    }
    std::filesystem::path folder =
        std::filesystem::path(home) / "Library" / "Application Support" / "Biohazard Outbreak Launcher" / "Packs" / "re4";
    std::error_code error;
    return std::filesystem::is_directory(folder, error) ? folder : std::filesystem::path();
}
}
