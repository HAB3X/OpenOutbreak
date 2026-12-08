// The content packs (packs.h)
#include "packs.h"

#include "mod_settings.h"

#include "ps2/runtime.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace Packs
{
namespace
{
const char* const OffOn[] = {"Off", "On", nullptr};

// The pack folders' names (sorted), and where they are
std::vector<std::string> g_names;
std::map<std::string, bool> g_on;
// Each pack's button text, kept for the rows' names (they must outlive the menus)
std::vector<std::string> g_labels;

std::filesystem::path Root()
{
    return std::filesystem::path(ps2_settings_root()) / "Biohazard Outbreak Launcher" / "Packs";
}

std::string Label(const std::string& folder)
{
    return folder == "re4" ? "RE4 content" : folder;
}

bool DefaultOn(const std::string& folder) { return folder == "re4"; }
}

void AddSettings()
{
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(Root(), error))
    {
        if (entry.is_directory(error))
        {
            g_names.push_back(entry.path().filename().string());
        }
    }
    std::sort(g_names.begin(), g_names.end());
    g_labels.reserve(g_names.size() * 2);
    for (const std::string& folder : g_names)
    {
        g_labels.push_back(Label(folder));
        g_labels.push_back(folder == "re4"
                               ? "RE4's enemies, objects and weapons, from your own RE4 disc. Applies at the next start"
                               : "A texture pack laid over the game's pictures. Applies at the next start");
        const std::string& label = g_labels[g_labels.size() - 2];
        const std::string& description = g_labels.back();
        ModSettings::Add({"Gameplay", "Content packs", label.c_str(), description.c_str(), OffOn, DefaultOn(folder) ? 1 : 0});
    }
}

void Prepare(const char* settingsDir)
{
    // The choices saved: lines of "Gameplay: <button> = On or Off"
    std::map<std::string, std::string> saved;
    std::ifstream file(std::string(settingsDir) + "/options.txt");
    for (std::string line; std::getline(file, line);)
    {
        const size_t colon = line.find(": "), equals = line.rfind(" = ");
        if (colon != std::string::npos && equals != std::string::npos && equals > colon && line.compare(0, colon, "Gameplay") == 0)
        {
            saved[line.substr(colon + 2, equals - colon - 2)] = line.substr(equals + 3);
        }
    }
    std::vector<std::string> textures;
    for (const std::string& folder : g_names)
    {
        const auto found = saved.find(Label(folder));
        const bool on = found != saved.end() ? found->second == "On" : DefaultOn(folder);
        g_on[folder] = on;
        if (on && folder != "re4")
        {
            textures.push_back((Root() / folder).string());
        }
    }
    if (!g_names.empty())
    {
        std::ofstream out(std::string(settingsDir) + "/textures.txt");
        out << "# The texture packs that are on (Game settings, Content packs): a folder a line. Written as the game starts\n";
        for (const std::string& folder : textures)
        {
            out << folder << "\n";
        }
    }
}

bool On(const std::string& name)
{
    const auto found = g_on.find(name);
    return found != g_on.end() ? found->second : DefaultOn(name);
}
}
