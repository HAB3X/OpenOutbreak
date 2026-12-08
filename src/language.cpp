// The Language setting (language.h)
#include "language.h"

#include "mod_settings.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace Language
{
namespace
{
const char* const Choices[] = {"English", "Japanese", nullptr};
}

void AddSettings()
{
    ModSettings::Add({"Language", nullptr, "Language",
                      "English needs the patch the launcher makes from your disc. Applies at the next start",
                      Choices, 0});
}

const char* Patch(const char* settingsDir)
{
    const std::string options = std::string(settingsDir) + "/options.txt";
    std::ifstream file(options);
    for (std::string line; std::getline(file, line);)
    {
        if (line == "Language: Language = Japanese")
        {
            return nullptr;
        }
    }
    static std::string path;
    path = std::string(settingsDir) + "/english.patch";
    std::error_code error;
    return std::filesystem::is_regular_file(path, error) ? path.c_str() : nullptr;
}
}
