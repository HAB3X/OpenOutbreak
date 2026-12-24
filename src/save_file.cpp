// A save as one plain file (save_file.h)
#include "save_file.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <system_error>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace SaveFile
{
namespace
{
namespace fs = std::filesystem;

const uint8_t Magic[8] = {'O', 'B', 'S', 'A', 'V', 'E', 0x1A, '\n'};
constexpr uint32_t Version = 1;
constexpr size_t NameBytes = 32;

uint32_t Crc32(const uint8_t* data, size_t size)
{
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++)
    {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
        {
            crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
        }
    }
    return ~crc;
}

struct Writer
{
    std::vector<uint8_t> bytes;
    void Bytes(const void* data, size_t size)
    {
        const uint8_t* b = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), b, b + size);
    }
    void Number(uint64_t v, int size)
    {
        for (int i = 0; i < size; i++)
        {
            bytes.push_back(static_cast<uint8_t>(v >> (8 * i)));
        }
    }
    void Name(const std::string& name)
    {
        char padded[NameBytes] = {};
        std::memcpy(padded, name.data(), std::min(name.size(), NameBytes - 1));
        Bytes(padded, NameBytes);
    }
};

// Reads that fail once the bytes run out (`ok` stays false from then on)
struct Parser
{
    const std::vector<uint8_t>& bytes;
    size_t at = 0;
    bool ok = true;

    const uint8_t* Take(size_t size)
    {
        if (!ok || size > bytes.size() - at)
        {
            ok = false;
            return nullptr;
        }
        at += size;
        return bytes.data() + at - size;
    }
    uint64_t Number(int size)
    {
        const uint8_t* b = Take(static_cast<size_t>(size));
        uint64_t v = 0;
        for (int i = 0; b != nullptr && i < size; i++)
        {
            v |= uint64_t(b[i]) << (8 * i);
        }
        return v;
    }
    std::string Name()
    {
        const uint8_t* b = Take(NameBytes);
        return b == nullptr ? std::string() : std::string(reinterpret_cast<const char*>(b), strnlen(reinterpret_cast<const char*>(b), NameBytes));
    }
    void Time(SaveCard::Time& t)
    {
        if (const uint8_t* b = Take(t.size()))
        {
            std::memcpy(t.data(), b, t.size());
        }
    }
};

std::FILE* Open(const fs::path& path, const char* mode)
{
#ifdef _WIN32
    return _wfopen(path.c_str(), mode[0] == 'r' ? L"rb" : L"wb"); // (a path may have letters outside the system's code page)
#else
    return std::fopen(path.c_str(), mode);
#endif
}

// The file's data pushed out of the system's caches to the disk
bool FlushToDisk(std::FILE* file)
{
    if (std::fflush(file) != 0)
    {
        return false;
    }
#ifdef _WIN32
    return _commit(_fileno(file)) == 0;
#elif defined(__APPLE__)
    // (fsync on macOS leaves the data in the drive's own cache; F_FULLFSYNC does not. Some file systems lack it: fsync then)
    return fcntl(fileno(file), F_FULLFSYNC) == 0 || fsync(fileno(file)) == 0;
#else
    return fsync(fileno(file)) == 0;
#endif
}

// `from` takes the name `to`, replacing it, in one step
bool Replace(const fs::path& from, const fs::path& to, std::string& why)
{
#ifdef _WIN32
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        why = "could not rename to " + to.string() + " (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
#else
    if (std::rename(from.c_str(), to.c_str()) != 0)
    {
        why = "could not rename to " + to.string() + ": " + std::strerror(errno);
        return false;
    }
    // The folder's own record of the rename flushed too (best effort: the save is whole either way, old or new)
    const int folder = open(to.parent_path().c_str(), O_RDONLY);
    if (folder >= 0)
    {
        fsync(folder);
        close(folder);
    }
#endif
    return true;
}
}

std::vector<uint8_t> Encode(const Save& save)
{
    Writer w;
    w.Bytes(Magic, sizeof(Magic));
    w.Number(Version, 4);
    w.Number(save.game, 4);
    w.Number(static_cast<uint64_t>(save.savedAt), 8);
    w.Number(save.card.formatted ? 1 : 0, 4);
    w.Bytes(save.card.formatTime.data(), save.card.formatTime.size());
    w.Number(save.card.folders.size(), 4);
    for (const SaveCard::Folder& folder : save.card.folders)
    {
        w.Name(folder.name);
        w.Number(folder.mode, 4);
        w.Bytes(folder.created.data(), folder.created.size());
        w.Bytes(folder.modified.data(), folder.modified.size());
        w.Number(folder.files.size(), 4);
        for (const SaveCard::File& file : folder.files)
        {
            w.Name(file.name);
            w.Number(file.mode, 4);
            w.Bytes(file.created.data(), file.created.size());
            w.Bytes(file.modified.data(), file.modified.size());
            w.Number(file.data.size(), 4);
            w.Number(Crc32(file.data.data(), file.data.size()), 4);
            w.Bytes(file.data.data(), file.data.size());
        }
    }
    w.Number(Crc32(w.bytes.data(), w.bytes.size()), 4);
    return std::move(w.bytes);
}

bool Decode(const std::vector<uint8_t>& bytes, Save& save, std::string& why)
{
    save = Save{};
    Parser p{bytes};
    const uint8_t* magic = p.Take(sizeof(Magic));
    if (magic == nullptr || std::memcmp(magic, Magic, sizeof(Magic)) != 0)
    {
        why = "not a save file (it does not start with OBSAVE)";
        return false;
    }
    const uint32_t version = static_cast<uint32_t>(p.Number(4));
    if (!p.ok || version != Version)
    {
        why = "a save file of version " + std::to_string(version) + "; this game reads version " + std::to_string(Version);
        return false;
    }
    // The whole file's check first: a cut-off or changed file is said to be that, whatever its parts then look like
    if (bytes.size() < p.at + 4 || Crc32(bytes.data(), bytes.size() - 4) != (Parser{bytes, bytes.size() - 4}.Number(4)))
    {
        why = "the save file is cut off or changed (its check does not match)";
        return false;
    }
    save.game = static_cast<uint32_t>(p.Number(4));
    save.savedAt = static_cast<int64_t>(p.Number(8));
    const uint64_t formatted = p.Number(4);
    save.card.formatted = formatted == 1;
    p.Time(save.card.formatTime);
    const uint64_t folders = p.Number(4);
    for (uint64_t f = 0; p.ok && f < folders; f++)
    {
        SaveCard::Folder folder;
        folder.name = p.Name();
        folder.mode = static_cast<uint16_t>(p.Number(4));
        p.Time(folder.created);
        p.Time(folder.modified);
        const uint64_t files = p.Number(4);
        for (uint64_t i = 0; p.ok && i < files; i++)
        {
            SaveCard::File file;
            file.name = p.Name();
            file.mode = static_cast<uint16_t>(p.Number(4));
            p.Time(file.created);
            p.Time(file.modified);
            const size_t size = static_cast<size_t>(p.Number(4));
            const uint32_t crc = static_cast<uint32_t>(p.Number(4));
            const uint8_t* data = p.Take(size);
            if (data == nullptr || Crc32(data, size) != crc)
            {
                why = "the save file's " + folder.name + "/" + file.name + " is damaged";
                return false;
            }
            file.data.assign(data, data + size);
            folder.files.push_back(std::move(file));
        }
        save.card.folders.push_back(std::move(folder));
    }
    if (!p.ok || formatted > 1 || p.at + 4 != bytes.size() || (!save.card.formatted && !save.card.folders.empty()))
    {
        why = "the save file's contents do not add up";
        return false;
    }
    return true;
}

bool ReadAll(const fs::path& path, std::vector<uint8_t>& bytes, std::string& why)
{
    bytes.clear();
    std::FILE* file = Open(path, "rb");
    if (file == nullptr)
    {
        why = "could not open " + path.string() + ": " + std::strerror(errno);
        return false;
    }
    uint8_t buffer[65536];
    size_t got;
    while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }
    const bool failed = std::ferror(file) != 0;
    std::fclose(file);
    if (failed)
    {
        why = "could not read " + path.string();
    }
    return !failed;
}

bool WriteSafely(const fs::path& path, const std::vector<uint8_t>& bytes, std::string& why)
{
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    fs::path temporary = path;
    temporary += ".tmp";
    std::FILE* file = Open(temporary, "wb");
    if (file == nullptr)
    {
        why = "could not make " + temporary.string() + ": " + std::strerror(errno);
        return false;
    }
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() && FlushToDisk(file);
    const int writeError = errno;
    const bool closed = std::fclose(file) == 0;
    std::vector<uint8_t> back;
    std::string readWhy;
    if (!written || !closed)
    {
        why = "could not write " + temporary.string() + ": " + std::strerror(written ? errno : writeError);
    }
    else if (!ReadAll(temporary, back, readWhy) || back != bytes)
    {
        why = temporary.string() + " did not read back as written";
    }
    else if (Replace(temporary, path, why))
    {
        return true;
    }
    fs::remove(temporary, ec);
    return false;
}

bool Load(const fs::path& path, Save& save, std::string& why)
{
    std::vector<uint8_t> bytes;
    return ReadAll(path, bytes, why) && Decode(bytes, save, why);
}

bool Store(const fs::path& path, const Save& save, std::string& why)
{
    // Only a save that reads back is ever written
    const std::vector<uint8_t> bytes = Encode(save);
    Save check;
    if (!Decode(bytes, check, why) || !(check.card == save.card))
    {
        why = "the save could not be put in a file: " + (why.empty() ? std::string("a name is too long") : why);
        return false;
    }
    return WriteSafely(path, bytes, why);
}
}
