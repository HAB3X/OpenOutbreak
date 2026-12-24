// A PS2 memory card's image read and built (save_card.h). The layout is the one both games' libmc2 leaves on a card it formats, read
// from cards formatted by File 1 and by File 2 (their superblocks are the same, byte for byte):
//  - page 0, the superblock: "Sony PS2 Memory Card Format 1.2.0.0", then at 0x28 the page's bytes (512), a cluster's pages (2), a
//    block's pages (16), 0xFF00; at 0x30 the card's clusters (8192), the first data cluster (41), the data clusters (8135), the root
//    directory's cluster (0), the two backup blocks (1023, 1022); at 0x50 the clusters listing the FAT's clusters (8); at 0xD0 the bad
//    blocks (none: FF); at 0x150 the card's type (2) and flags (0x2B). The bytes from 0x152 are kept as those cards have them
//  - cluster 8 lists the FAT's clusters (9 to 40); the FAT has a word for each data cluster: 0x80000000 + the next cluster of its
//    chain, 0xFFFFFFFF at a chain's end, 0x7FFFFFFF free; the words past the data clusters are 0xFFFFFFFF
//  - a directory is a chain of 512 byte entries (two a cluster): 0 mode (0x8000 in use, 0x20 a directory), 4 length (a file's bytes;
//    a directory's entries, kept in its entry in its parent, and for the root in its own "."), 8 created, 0x10 first cluster,
//    0x14 (a folder's ".") the folder's place in the root, 0x18 modified, 0x40 name. The first two entries are "." and ".."
//  - a page's spare area starts with its ECC (ps2/memcard_ecc.h); an erased page is FF with an FF spare area
#include "save_card.h"

#include "ps2/memcard_ecc.h"

#include <algorithm>
#include <cstring>

namespace SaveCard
{
namespace
{
constexpr uint32_t PageBytes = 512, RawPage = 528, ClusterPages = 2, ClusterBytes = PageBytes * ClusterPages;
constexpr uint32_t CardClusters = 8192, ListCluster = 8, FatFirst = 9, FatClusters = 32, DataFirst = 41, DataClusters = 8135;
constexpr uint32_t EntryBytes = 512, NameBytes = 32;
constexpr uint32_t Chained = 0x80000000, ChainEnd = 0xFFFFFFFF, Free = 0x7FFFFFFF;
constexpr uint16_t InUse = 0x8000, Directory = 0x0020, RootParentMode = 0xA426, FolderMode = 0x8427;
constexpr uint32_t EntryLength = 0x04, EntryCreated = 0x08, EntryCluster = 0x10, EntryPlace = 0x14, EntryModified = 0x18, EntryName = 0x40;
const char Magic[] = "Sony PS2 Memory Card Format 1.2.0.0";

uint32_t Word(const uint8_t* at) { return uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24; }
uint16_t Half(const uint8_t* at) { return static_cast<uint16_t>(at[0] | at[1] << 8); }
void PutWord(uint8_t* at, uint32_t v)
{
    for (int i = 0; i < 4; i++)
    {
        at[i] = static_cast<uint8_t>(v >> (8 * i));
    }
}
void PutHalf(uint8_t* at, uint16_t v)
{
    at[0] = static_cast<uint8_t>(v);
    at[1] = static_cast<uint8_t>(v >> 8);
}

// The superblock's fixed part, built from the constants above (Build) and required (Read)
std::array<uint8_t, PageBytes> Superblock()
{
    std::array<uint8_t, PageBytes> s{};
    std::memcpy(s.data(), Magic, sizeof(Magic) - 1);
    PutHalf(&s[0x28], PageBytes);
    PutHalf(&s[0x2A], ClusterPages);
    PutHalf(&s[0x2C], 16);
    PutHalf(&s[0x2E], 0xFF00);
    PutWord(&s[0x30], CardClusters);
    PutWord(&s[0x34], DataFirst);
    PutWord(&s[0x38], DataClusters);
    PutWord(&s[0x3C], 0);
    PutWord(&s[0x40], 1023);
    PutWord(&s[0x44], 1022);
    PutWord(&s[0x50], ListCluster);
    std::memset(&s[0xD0], 0xFF, 0x80);
    s[0x150] = 2;
    s[0x151] = 0x2B;
    // As the games' formatted cards have them (their meaning is not needed here)
    static const uint8_t unk_0x152[] = {0xFF, 0xFF, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
                                        0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                        0x41, 0x1F, 0x00, 0x00};
    std::memcpy(&s[0x152], unk_0x152, sizeof(unk_0x152));
    std::memset(&s[0x174], 0xFF, PageBytes - 0x174);
    return s;
}

// --- reading

struct Reader
{
    const std::vector<uint8_t>& image;
    std::vector<uint32_t> fat = {};
    mutable std::vector<bool> taken = std::vector<bool>(DataClusters, false); // the data clusters some chain already has

    const uint8_t* Page(uint32_t page) const { return image.data() + size_t(page) * RawPage; }

    void Cluster(uint32_t cluster, std::vector<uint8_t>& to) const
    {
        for (uint32_t p = 0; p < ClusterPages; p++)
        {
            const uint8_t* page = Page(cluster * ClusterPages + p);
            to.insert(to.end(), page, page + PageBytes);
        }
    }

    // A chain's clusters' bytes, from its first data cluster
    bool Chain(uint32_t first, uint32_t bytes, std::vector<uint8_t>& to, std::string& why) const
    {
        to.clear();
        uint32_t cluster = first;
        while (to.size() < bytes)
        {
            if (cluster >= DataClusters)
            {
                why = "a chain of clusters leaves the card";
                return false;
            }
            if (taken[cluster])
            {
                why = "a cluster is in two chains, or a chain loops";
                return false;
            }
            taken[cluster] = true;
            Cluster(DataFirst + cluster, to);
            const uint32_t next = fat[cluster];
            if (next == ChainEnd)
            {
                break;
            }
            if ((next & Chained) == 0)
            {
                why = "a chain of clusters runs into a free cluster";
                return false;
            }
            cluster = next & ~Chained;
        }
        if (to.size() < bytes)
        {
            why = "a file or directory is longer than its clusters";
            return false;
        }
        to.resize(bytes);
        return true;
    }
};

std::string Name(const uint8_t* entry)
{
    const char* name = reinterpret_cast<const char*>(entry + EntryName);
    return std::string(name, strnlen(name, NameBytes));
}

Time TimeAt(const uint8_t* at)
{
    Time t;
    std::memcpy(t.data(), at, t.size());
    return t;
}

bool ReadFolder(const Reader& reader, const uint8_t* entry, Folder& folder, std::string& why)
{
    folder.name = Name(entry);
    folder.mode = Half(entry);
    folder.created = TimeAt(entry + EntryCreated);
    folder.modified = TimeAt(entry + EntryModified);
    const uint32_t count = Word(entry + EntryLength);
    std::vector<uint8_t> entries;
    if (count < 2 || count > DataClusters * 2 || !reader.Chain(Word(entry + EntryCluster), count * EntryBytes, entries, why))
    {
        why = "the folder " + folder.name + ": " + (why.empty() ? "its length is wrong" : why);
        return false;
    }
    for (uint32_t i = 2; i < count; i++)
    {
        const uint8_t* e = entries.data() + size_t(i) * EntryBytes;
        const uint16_t mode = Half(e);
        if ((mode & InUse) == 0)
        {
            continue; // a deleted file's entry
        }
        if (mode & Directory)
        {
            why = "the folder " + folder.name + " has a folder in it (" + Name(e) + ")";
            return false;
        }
        File file;
        file.name = Name(e);
        file.mode = mode;
        file.created = TimeAt(e + EntryCreated);
        file.modified = TimeAt(e + EntryModified);
        const uint32_t size = Word(e + EntryLength);
        if (size > DataClusters * ClusterBytes || (size != 0 && !reader.Chain(Word(e + EntryCluster), size, file.data, why)))
        {
            why = "the file " + folder.name + "/" + file.name + ": " + (why.empty() ? "its length is wrong" : why);
            return false;
        }
        folder.files.push_back(std::move(file));
    }
    return true;
}
}

bool Read(const std::vector<uint8_t>& image, Card& card, std::string& why)
{
    card = Card{};
    why.clear();
    if (image.size() != ImageBytes)
    {
        why = "the image is " + std::to_string(image.size()) + " bytes; an 8 MB card with its spare bytes is " + std::to_string(ImageBytes);
        return false;
    }
    Reader reader{image};
    const uint8_t* super = reader.Page(0);
    bool blank = true;
    for (uint32_t i = 0; i < PageBytes && blank; i++)
    {
        blank = super[i] == 0xFF;
    }
    if (blank)
    {
        return true; // not formatted
    }
    // Everything up to the bad block list must be the layout this code knows (the sizes and where things are)
    const std::array<uint8_t, PageBytes> known = Superblock();
    if (std::memcmp(super, known.data(), 0xD0) != 0)
    {
        why = "the card's superblock is not an 8 MB PS2 card's as the games format it";
        return false;
    }
    std::vector<uint8_t> list;
    reader.Cluster(ListCluster, list);
    std::vector<uint8_t> fat;
    for (uint32_t i = 0; i < FatClusters; i++)
    {
        const uint32_t cluster = Word(list.data() + 4 * i);
        if (cluster >= CardClusters)
        {
            why = "the card's list of FAT clusters is damaged";
            return false;
        }
        reader.Cluster(cluster, fat);
    }
    reader.fat.resize(CardClusters);
    for (uint32_t i = 0; i < CardClusters; i++)
    {
        reader.fat[i] = Word(fat.data() + 4 * i);
    }
    // The root: its own "." entry has its length
    std::vector<uint8_t> root;
    reader.Cluster(DataFirst, root);
    const uint32_t count = Word(root.data() + EntryLength);
    if ((Half(root.data()) & (InUse | Directory)) != (InUse | Directory) || count < 2 || count > DataClusters * 2)
    {
        why = "the root directory's first entry is damaged";
        return false;
    }
    card.formatTime = TimeAt(root.data() + EntryCreated);
    if (!reader.Chain(0, count * EntryBytes, root, why))
    {
        why = "the root directory: " + why;
        return false;
    }
    for (uint32_t i = 2; i < count; i++)
    {
        const uint8_t* e = root.data() + size_t(i) * EntryBytes;
        const uint16_t mode = Half(e);
        if ((mode & InUse) == 0)
        {
            continue;
        }
        if ((mode & Directory) == 0)
        {
            why = "the card has a file outside a save folder (" + Name(e) + ")";
            return false;
        }
        Folder folder;
        if (!ReadFolder(reader, e, folder, why))
        {
            return false;
        }
        card.folders.push_back(std::move(folder));
    }
    card.formatted = true;
    return true;
}

// --- building

namespace
{
struct Builder
{
    std::vector<uint8_t> image = std::vector<uint8_t>(ImageBytes, 0xFF);
    std::vector<uint32_t> fat = std::vector<uint32_t>(CardClusters, Free);
    uint32_t next = 0; // the next free data cluster

    void WritePage(uint32_t page, const uint8_t* data)
    {
        uint8_t* to = image.data() + size_t(page) * RawPage;
        std::memcpy(to, data, PageBytes);
        Ps2::MemcardEcc(data, PageBytes, to + PageBytes); // (the spare area's last four bytes stay FF)
    }

    void WriteCluster(uint32_t cluster, const uint8_t* data)
    {
        for (uint32_t p = 0; p < ClusterPages; p++)
        {
            WritePage(cluster * ClusterPages + p, data + p * PageBytes);
        }
    }

    // The bytes in a new chain of data clusters (at least one; the last one's rest zero): the chain's first cluster
    bool Store(const std::vector<uint8_t>& bytes, uint32_t& first, std::string& why)
    {
        const uint32_t clusters = bytes.empty() ? 1 : static_cast<uint32_t>((bytes.size() + ClusterBytes - 1) / ClusterBytes);
        if (clusters > DataClusters - next)
        {
            why = "the saves do not fit on an 8 MB card";
            return false;
        }
        first = next;
        for (uint32_t i = 0; i < clusters; i++, next++)
        {
            std::array<uint8_t, ClusterBytes> cluster{};
            const size_t at = size_t(i) * ClusterBytes;
            if (at < bytes.size())
            {
                std::memcpy(cluster.data(), bytes.data() + at, std::min<size_t>(ClusterBytes, bytes.size() - at));
            }
            WriteCluster(DataFirst + next, cluster.data());
            fat[next] = i + 1 < clusters ? Chained | (next + 1) : ChainEnd;
        }
        return true;
    }
};

bool PutName(uint8_t* entry, const std::string& name, std::string& why)
{
    if (name.empty() || name.size() >= NameBytes || name.find('/') != std::string::npos || name == "." || name == "..")
    {
        why = "\"" + name + "\" is not a name a card can hold (1 to 31 bytes)";
        return false;
    }
    std::memcpy(entry + EntryName, name.data(), name.size());
    return true;
}

void PutEntry(uint8_t* entry, uint16_t mode, uint32_t length, const Time& created, const Time& modified, uint32_t cluster)
{
    PutHalf(entry, mode);
    PutWord(entry + EntryLength, length);
    std::memcpy(entry + EntryCreated, created.data(), created.size());
    PutWord(entry + EntryCluster, cluster);
    std::memcpy(entry + EntryModified, modified.data(), modified.size());
}
}

bool Build(const Card& card, std::vector<uint8_t>& image, std::string& why)
{
    why.clear();
    Builder b;
    if (!card.formatted)
    {
        if (!card.folders.empty())
        {
            why = "a card that is not formatted cannot hold saves";
            return false;
        }
        image = std::move(b.image);
        return true;
    }
    // The root directory first (cluster 0, as libmc2 puts it), then each folder's directory and files
    const uint32_t rootCount = 2 + static_cast<uint32_t>(card.folders.size());
    std::vector<uint8_t> root(size_t(rootCount) * EntryBytes, 0);
    PutEntry(root.data(), FolderMode, rootCount, card.formatTime, card.formatTime, 0);
    root[EntryName] = '.';
    PutEntry(root.data() + EntryBytes, RootParentMode, 0, card.formatTime, card.formatTime, 0);
    root[EntryBytes + EntryName] = root[EntryBytes + EntryName + 1] = '.';
    uint32_t rootFirst = 0;
    if (!b.Store(root, rootFirst, why)) // (its clusters are kept now and written again below, once the folders' clusters are known)
    {
        return false;
    }
    for (size_t f = 0; f < card.folders.size(); f++)
    {
        const Folder& folder = card.folders[f];
        const uint32_t count = 2 + static_cast<uint32_t>(folder.files.size());
        std::vector<uint8_t> entries(size_t(count) * EntryBytes, 0);
        PutEntry(entries.data(), FolderMode, 0, folder.created, folder.created, 0);
        PutWord(entries.data() + EntryPlace, static_cast<uint32_t>(2 + f));
        entries[EntryName] = '.';
        PutEntry(entries.data() + EntryBytes, FolderMode, 0, folder.created, folder.created, 0);
        entries[EntryBytes + EntryName] = entries[EntryBytes + EntryName + 1] = '.';
        uint32_t folderFirst = 0;
        if (!b.Store(entries, folderFirst, why))
        {
            return false;
        }
        for (size_t i = 0; i < folder.files.size(); i++)
        {
            const File& file = folder.files[i];
            uint8_t* e = entries.data() + (2 + i) * EntryBytes;
            uint32_t first = 0;
            if (!PutName(e, file.name, why) || !b.Store(file.data, first, why))
            {
                return false;
            }
            PutEntry(e, file.mode, static_cast<uint32_t>(file.data.size()), file.created, file.modified, first);
        }
        // The folder's directory is whole clusters one after another from folderFirst (Store), so it is written over in place
        for (size_t at = 0; at < entries.size(); at += ClusterBytes)
        {
            std::array<uint8_t, ClusterBytes> cluster{};
            std::memcpy(cluster.data(), entries.data() + at, std::min<size_t>(ClusterBytes, entries.size() - at));
            b.WriteCluster(DataFirst + folderFirst + static_cast<uint32_t>(at / ClusterBytes), cluster.data());
        }
        uint8_t* e = root.data() + (2 + f) * EntryBytes;
        if (!PutName(e, folder.name, why))
        {
            return false;
        }
        PutEntry(e, folder.mode, count, folder.created, folder.modified, folderFirst);
    }
    for (size_t at = 0; at < root.size(); at += ClusterBytes)
    {
        std::array<uint8_t, ClusterBytes> cluster{};
        std::memcpy(cluster.data(), root.data() + at, std::min<size_t>(ClusterBytes, root.size() - at));
        b.WriteCluster(DataFirst + rootFirst + static_cast<uint32_t>(at / ClusterBytes), cluster.data());
    }
    // The superblock, the list of the FAT's clusters, and the FAT
    b.WritePage(0, Superblock().data());
    std::array<uint8_t, ClusterBytes> list;
    list.fill(0xFF);
    for (uint32_t i = 0; i < FatClusters; i++)
    {
        PutWord(&list[4 * i], FatFirst + i);
    }
    b.WriteCluster(ListCluster, list.data());
    for (uint32_t i = DataClusters; i < CardClusters; i++)
    {
        b.fat[i] = ChainEnd;
    }
    for (uint32_t c = 0; c < FatClusters; c++)
    {
        std::array<uint8_t, ClusterBytes> cluster;
        for (uint32_t i = 0; i < ClusterBytes / 4; i++)
        {
            PutWord(&cluster[4 * i], b.fat[c * (ClusterBytes / 4) + i]);
        }
        b.WriteCluster(FatFirst + c, cluster.data());
    }
    image = std::move(b.image);
    return true;
}
}
