// The save files of one game and profile (save_slots.h)
#include "save_slots.h"

#include <algorithm>
#include <ctime>
#include <system_error>

namespace SaveSlots
{
namespace
{
namespace fs = std::filesystem;

constexpr const char* ImportedMarker = "imported.txt";
constexpr const char* BackupsFolder = "Backups";

// A card's own form of a time (save_card.h)
SaveCard::Time CardTime(int64_t now)
{
    const std::time_t t = static_cast<std::time_t>(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    const int year = local.tm_year + 1900;
    return {0,
            static_cast<uint8_t>(local.tm_sec),
            static_cast<uint8_t>(local.tm_min),
            static_cast<uint8_t>(local.tm_hour),
            static_cast<uint8_t>(local.tm_mday),
            static_cast<uint8_t>(local.tm_mon + 1),
            static_cast<uint8_t>(year),
            static_cast<uint8_t>(year >> 8)};
}

bool ReadCard(const fs::path& image, SaveCard::Card& card, std::string& why)
{
    std::vector<uint8_t> bytes;
    if (!SaveFile::ReadAll(image, bytes, why))
    {
        return false;
    }
    if (!SaveCard::Read(bytes, card, why))
    {
        why = image.filename().string() + ": " + why;
        return false;
    }
    return true;
}
}

std::string Stamp(int64_t now)
{
    const std::time_t t = static_cast<std::time_t>(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H-%M-%S", &local);
    return text;
}

std::vector<std::string> List(const fs::path& folder)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec))
    {
        if (entry.is_regular_file(ec) && entry.path().extension() == SaveFile::Extension)
        {
            names.push_back(entry.path().stem().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

fs::path Path(const fs::path& folder, const std::string& slot) { return folder / (slot + SaveFile::Extension); }

std::string FreeName(const fs::path& folder, const std::string& base)
{
    std::error_code ec;
    std::string name = base;
    for (int n = 2; fs::exists(Path(folder, name), ec); n++)
    {
        name = base + " " + std::to_string(n);
    }
    return name;
}

bool NewSlot(const fs::path& folder, const std::string& slot, uint32_t game, int64_t now, std::string& why)
{
    std::error_code ec;
    if (fs::exists(Path(folder, slot), ec))
    {
        why = "there is already a save named " + slot;
        return false;
    }
    SaveFile::Save save;
    save.game = game;
    save.savedAt = now;
    save.card.formatted = true;
    save.card.formatTime = CardTime(now);
    return SaveFile::Store(Path(folder, slot), save, why);
}

bool SlotToImage(const fs::path& slot, const fs::path& image, std::string& why)
{
    SaveFile::Save save;
    std::vector<uint8_t> bytes;
    return SaveFile::Load(slot, save, why) && SaveCard::Build(save.card, bytes, why) && SaveFile::WriteSafely(image, bytes, why);
}

bool ImageToSlot(const fs::path& image, const fs::path& slot, uint32_t game, int64_t now, bool& wrote, std::string& why)
{
    wrote = false;
    SaveFile::Save save;
    if (!ReadCard(image, save.card, why))
    {
        return false;
    }
    std::error_code ec;
    if (fs::exists(slot, ec))
    {
        SaveFile::Save old;
        std::string oldWhy;
        if (SaveFile::Load(slot, old, oldWhy) && old.card == save.card)
        {
            return true;
        }
    }
    save.game = game;
    save.savedAt = now;
    wrote = SaveFile::Store(slot, save, why);
    return wrote;
}

bool ImportCard(const fs::path& image, const fs::path& folder, const std::string& base, uint32_t game, int64_t now, std::string& slot,
                std::string& why)
{
    SaveFile::Save save;
    if (!ReadCard(image, save.card, why))
    {
        return false;
    }
    save.game = game;
    save.savedAt = now;
    slot = FreeName(folder, base);
    return SaveFile::Store(Path(folder, slot), save, why);
}

Import ImportOnce(const fs::path& image, const fs::path& folder, uint32_t game, int64_t now, std::string& slot, std::string& why)
{
    std::error_code ec;
    const fs::path marker = folder / ImportedMarker;
    if (fs::exists(marker, ec))
    {
        return Import::DoneBefore;
    }
    std::string note;
    Import result = Import::NothingToImport;
    SaveFile::Save save;
    if (!fs::exists(image, ec))
    {
        note = "No memory card image was found at " + image.string() + ".\n";
    }
    else if (!ReadCard(image, save.card, why))
    {
        return Import::Failed;
    }
    else if (save.card.folders.empty())
    {
        note = "The memory card image " + image.string() + " had no saves on it.\n";
    }
    else
    {
        if (!ImportCard(image, folder, "Memory card", game, now, slot, why))
        {
            return Import::Failed;
        }
        note = "The saves on the memory card image " + image.string() + " were copied into \"" + slot + SaveFile::Extension +
               "\" on " + Stamp(now) + ". The image itself was not changed.\n";
        result = Import::Imported;
    }
    note += "Delete this file to make the game look at the memory card image again.\n";
    if (!SaveFile::WriteSafely(marker, std::vector<uint8_t>(note.begin(), note.end()), why))
    {
        return Import::Failed;
    }
    return result;
}

std::vector<fs::path> Backups(const fs::path& folder, const std::string& slot)
{
    // "<slot> " then a stamp (19 characters), so that "Save 1" does not take "Save 1 copy"'s backups for its own
    std::vector<fs::path> list;
    std::error_code ec;
    const std::string prefix = slot + " ";
    for (const fs::directory_entry& entry : fs::directory_iterator(folder / BackupsFolder, ec))
    {
        const std::string stem = entry.path().stem().string();
        if (entry.path().extension() == SaveFile::Extension && stem.size() == prefix.size() + Stamp(0).size() && stem.rfind(prefix, 0) == 0)
        {
            list.push_back(entry.path());
        }
    }
    std::sort(list.begin(), list.end());
    return list;
}

bool BackUp(const fs::path& folder, const std::string& slot, int64_t now, size_t keep, bool& made, std::string& why)
{
    made = false;
    std::vector<uint8_t> bytes, newest;
    if (!SaveFile::ReadAll(Path(folder, slot), bytes, why))
    {
        return false;
    }
    SaveFile::Save check;
    if (!SaveFile::Decode(bytes, check, why))
    {
        why = slot + " was not backed up: " + why; // (a damaged save must not push good backups out)
        return false;
    }
    std::vector<fs::path> backups = Backups(folder, slot);
    std::string ignored;
    if (!backups.empty() && SaveFile::ReadAll(backups.back(), newest, ignored) && newest == bytes)
    {
        return true;
    }
    const fs::path to = folder / BackupsFolder / (slot + " " + Stamp(now) + SaveFile::Extension);
    if (!SaveFile::WriteSafely(to, bytes, why))
    {
        return false;
    }
    made = true;
    backups.push_back(to);
    std::error_code ec;
    for (size_t i = 0; backups.size() - i > keep; i++)
    {
        fs::remove(backups[i], ec);
    }
    return true;
}

bool RestoreNewest(const fs::path& folder, const std::string& slot, int64_t now, std::string& restored, std::string& why)
{
    const std::vector<fs::path> backups = Backups(folder, slot);
    if (backups.empty())
    {
        why = "there is no backup of " + slot + " to put back";
        return false;
    }
    std::vector<uint8_t> bytes;
    SaveFile::Save check;
    if (!SaveFile::ReadAll(backups.back(), bytes, why) || !SaveFile::Decode(bytes, check, why))
    {
        return false;
    }
    // The slot as it is kept first, when it is a good save (a damaged one is what is being repaired); no backup is removed for it
    bool made = false;
    std::string backupWhy;
    std::error_code ec;
    SaveFile::Save current;
    if (fs::exists(Path(folder, slot), ec) && SaveFile::Load(Path(folder, slot), current, backupWhy) &&
        !BackUp(folder, slot, now, static_cast<size_t>(-1), made, why))
    {
        return false;
    }
    restored = backups.back().filename().string();
    return SaveFile::WriteSafely(Path(folder, slot), bytes, why);
}
}
