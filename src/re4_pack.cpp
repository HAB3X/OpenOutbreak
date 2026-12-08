// The RE4 pack (re4_pack.h)
#include "re4_pack.h"

#include "packs.h"

#include "ps2/runtime.h"

#include <cstdlib>

namespace Re4Pack
{
std::filesystem::path Folder()
{
    if (const char* folder = std::getenv("BH_RE4_PACK"))
    {
        return folder;
    }
    // Switched off in Game settings (Content packs)
    if (!Packs::On("re4"))
    {
        return {};
    }
    // The launcher's folder beside the games' settings folders, where the Studio's build writes the pack
    // (tools/bh_enemy_brains.py's pack_folder); none when it hasn't been written
    std::filesystem::path folder = std::filesystem::path(ps2_settings_root()) / "Biohazard Outbreak Launcher" / "Packs" / "re4";
    std::error_code error;
    return std::filesystem::is_directory(folder, error) ? folder : std::filesystem::path();
}
}
