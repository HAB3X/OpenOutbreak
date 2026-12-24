// The plain save files (src/save_card.h, save_file.h, save_slots.h): the card image's file system read and built, the save file's
// format, the one-time import of a card image, backups, and that a write cut short never damages the save that was there. No disc
// and no game needed. With BH_TEST_CARD set to a real card image's path, that card is also read, rebuilt and compared.
#include "save_card.h"
#include "save_file.h"
#include "save_slots.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

static int g_failures = 0;
#define CHECK(condition)                                                          \
    do                                                                            \
    {                                                                             \
        if (!(condition))                                                         \
        {                                                                         \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition);              \
            g_failures++;                                                         \
        }                                                                         \
    } while (0)

namespace
{
constexpr uint32_t RawPage = 528;
constexpr int64_t Now = 1798100000; // a fixed time: the tests do not read the clock

std::vector<uint8_t> Pattern(size_t size, uint8_t seed)
{
    std::vector<uint8_t> bytes(size);
    for (size_t i = 0; i < size; i++)
    {
        bytes[i] = static_cast<uint8_t>(seed + i * 7 + (i >> 8));
    }
    return bytes;
}

// A card like the games': a save folder with a big file, the icons, and the network settings' folder
SaveCard::Card SampleCard(uint8_t seed = 1)
{
    SaveCard::Card card;
    card.formatted = true;
    card.formatTime = {0, 36, 54, 11, 20, 10, 0xEA, 0x07};
    SaveCard::Folder save;
    save.name = "BISLPM-65428";
    save.created = {0, 1, 2, 3, 4, 5, 0xEA, 0x07};
    save.modified = {0, 9, 8, 7, 6, 5, 0xEA, 0x07};
    save.files.push_back({"BISLPM-65428", 0x8497, save.created, save.modified, Pattern(229632, seed)});
    save.files.push_back({"icon.sys", 0x8497, save.created, save.created, Pattern(964, 3)});
    save.files.push_back({"icon_20.ico", 0x8497, save.created, save.created, Pattern(34840, 4)});
    save.files.push_back({"empty", 0x8497, save.created, save.created, {}});
    save.files.push_back({"exact", 0x8497, save.created, save.created, Pattern(2048, 5)});
    SaveCard::Folder net;
    net.name = "BISLPM-65286NET";
    net.created = net.modified = save.created;
    net.files.push_back({"BISLPM-65286NET", 0x8497, net.created, net.modified, Pattern(7148, 6)});
    card.folders = {save, net};
    return card;
}

uint32_t Word(const std::vector<uint8_t>& image, uint32_t page, uint32_t at)
{
    uint32_t v;
    std::memcpy(&v, image.data() + size_t(page) * RawPage + at, 4); // (the tests run on little-endian machines, as the game does)
    return v;
}

void PutWord(std::vector<uint8_t>& image, uint32_t page, uint32_t at, uint32_t v)
{
    std::memcpy(image.data() + size_t(page) * RawPage + at, &v, 4);
}

void WriteFile(const fs::path& path, const std::vector<uint8_t>& bytes)
{
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<uint8_t> ReadFile(const fs::path& path)
{
    std::vector<uint8_t> bytes;
    std::string why;
    SaveFile::ReadAll(path, bytes, why);
    return bytes;
}

// Page numbers in a built image: the FAT's first page, and a data cluster's first page
constexpr uint32_t FatPage = 18;
constexpr uint32_t DataPage(uint32_t cluster) { return (41 + cluster) * 2; }

void CardTests()
{
    std::string why;
    std::vector<uint8_t> image;
    SaveCard::Card back;

    // A blank card is every byte FF, and reads as not formatted
    CHECK(SaveCard::Build(SaveCard::Card{}, image, why) && image.size() == SaveCard::ImageBytes);
    CHECK(std::all_of(image.begin(), image.end(), [](uint8_t b) { return b == 0xFF; }));
    CHECK(SaveCard::Read(image, back, why) && !back.formatted && back.folders.empty());

    // A formatted, empty card
    SaveCard::Card empty;
    empty.formatted = true;
    empty.formatTime = {0, 1, 2, 3, 4, 5, 0xEA, 0x07};
    CHECK(SaveCard::Build(empty, image, why));
    CHECK(SaveCard::Read(image, back, why) && back == empty);
    // The layout a card formatted by either game has (read from such cards): the superblock's ECC is theirs, so the superblock is
    // theirs byte for byte; cluster 8 lists FAT clusters 9 to 40; the root is data cluster 0 with two entries; the FAT's words are
    // free up to the 8135 data clusters and FFFFFFFF past them
    static const uint8_t superEcc[12] = {0x07, 0x34, 0x4B, 0x77, 0x7F, 0x7F, 0x25, 0x71, 0x0E, 0x77, 0x7F, 0x7F};
    CHECK(std::memcmp(image.data() + 512, superEcc, 12) == 0);
    CHECK(std::memcmp(image.data(), "Sony PS2 Memory Card Format 1.2.0.0", 35) == 0);
    CHECK(Word(image, 16, 0) == 9 && Word(image, 16, 31 * 4) == 40 && Word(image, 16, 32 * 4) == 0xFFFFFFFF);
    CHECK(Word(image, FatPage, 0) == 0xFFFFFFFF && Word(image, FatPage, 4) == 0x7FFFFFFF); // the root's one cluster; the next is free
    CHECK(Word(image, FatPage + 63, 0x1FC) == 0xFFFFFFFF);                                 // the FAT's last word
    CHECK(Word(image, FatPage + 8134 / 128, (8134 % 128) * 4) == 0x7FFFFFFF &&
          Word(image, FatPage + 8135 / 128, (8135 % 128) * 4) == 0xFFFFFFFF);
    CHECK(Word(image, DataPage(0), 0) == 0x8427 && Word(image, DataPage(0), 4) == 2 && Word(image, DataPage(0) + 1, 0) == 0xA426);
    CHECK(image[size_t(1) * RawPage] == 0xFF && image[size_t(1) * RawPage + 512] == 0xFF); // an untouched page is erased, spare and all

    // Saves go in and come out the same: names, modes, times, sizes, every byte
    const SaveCard::Card sample = SampleCard();
    CHECK(SaveCard::Build(sample, image, why));
    CHECK(SaveCard::Read(image, back, why) && back == sample);
    // ... and a card rebuilt from what was read is the same image
    std::vector<uint8_t> again;
    CHECK(SaveCard::Build(back, again, why) && again == image);
    // The layout here: the root (4 entries) is clusters 0 and 1, the save folder's directory (7 entries) clusters 2 to 5, its first
    // file from cluster 6. The folder's own "." names the folder's place in the root (2) and has length 0, as libmc2 leaves it
    CHECK(Word(image, DataPage(1), 0) == 0x8427 && Word(image, DataPage(1), 4) == 7 && Word(image, DataPage(1), 0x10) == 2);
    CHECK(Word(image, DataPage(2), 0) == 0x8427 && Word(image, DataPage(2), 0x14) == 2 && Word(image, DataPage(2), 4) == 0);
    CHECK(Word(image, DataPage(3), 4) == 229632 && Word(image, DataPage(3), 0x10) == 6);

    // What does not fit or cannot be named is refused, with the reason
    SaveCard::Card big = sample;
    big.folders[0].files[0].data.assign(8135 * 1024, 1);
    CHECK(!SaveCard::Build(big, again, why) && why.find("do not fit") != std::string::npos);
    SaveCard::Card named = sample;
    named.folders[0].files[0].name = std::string(32, 'x');
    CHECK(!SaveCard::Build(named, again, why) && !why.empty());
    SaveCard::Card full = empty; // exactly full: the root's two clusters, a folder's two, and the rest one file
    full.folders.push_back({"F", 0x8427, {}, {}, {{"f", 0x8497, {}, {}, Pattern((8135 - 4) * 1024, 9)}}});
    CHECK(SaveCard::Build(full, again, why) && SaveCard::Read(again, back, why) && back == full);
    full.folders[0].files[0].data.push_back(0);
    CHECK(!SaveCard::Build(full, again, why));

    // Damage is said, never read around
    CHECK(!SaveCard::Read(std::vector<uint8_t>(1000), back, why) && why.find("bytes") != std::string::npos);
    std::vector<uint8_t> bad = image;
    bad[0] = 'X';
    CHECK(!SaveCard::Read(bad, back, why));
    bad = image;
    PutWord(bad, FatPage, 0, 0xFFFFFFFF); // the root's chain cut short: its four entries need two clusters
    CHECK(!SaveCard::Read(bad, back, why) && why.find("root") != std::string::npos);
    bad = image;
    PutWord(bad, FatPage, 7 * 4, 0x80000000 | 6); // the first file's chain made to loop
    CHECK(!SaveCard::Read(bad, back, why) && !why.empty());
    bad = image;
    PutWord(bad, FatPage, 7 * 4, 0x7FFFFFFF); // ... and to run into a free cluster
    CHECK(!SaveCard::Read(bad, back, why) && why.find("free") != std::string::npos);
    bad = image;
    PutWord(bad, DataPage(1), 4, 0x7FFFFFF0); // the folder's length past the card
    CHECK(!SaveCard::Read(bad, back, why));
    bad = image;
    PutWord(bad, DataPage(3), 0, 0x8427); // a folder in a folder
    CHECK(!SaveCard::Read(bad, back, why) && why.find("folder in it") != std::string::npos);

    // A deleted file's entry (its in-use bit clear) is skipped
    std::vector<uint8_t> deleted = image;
    uint8_t* entry = deleted.data() + size_t(DataPage(3) + 1) * RawPage; // the save folder's fourth entry: icon.sys
    CHECK(std::memcmp(entry + 0x40, "icon.sys", 9) == 0);
    entry[1] &= 0x7F;
    CHECK(SaveCard::Read(deleted, back, why) && back.folders[0].files.size() == sample.folders[0].files.size() - 1 &&
          back.folders[0].files[1].name == "icon_20.ico");

    // A real card, when one is given: read, rebuilt, read again, the same saves
    if (const char* real = std::getenv("BH_TEST_CARD"))
    {
        const std::vector<uint8_t> card = ReadFile(real);
        SaveCard::Card first, second;
        const bool read = SaveCard::Read(card, first, why);
        CHECK(read);
        CHECK(SaveCard::Build(first, again, why) && SaveCard::Read(again, second, why) && first == second);
        CHECK(!first.formatted || std::memcmp(card.data(), again.data(), 0xD0) == 0); // the superblock's sizes and places (a console-formatted card differs after them)
        size_t bytes = 0;
        for (const SaveCard::Folder& folder : first.folders)
        {
            for (const SaveCard::File& file : folder.files)
            {
                bytes += file.data.size();
            }
        }
        std::printf("real card %s: %s, %zu folders, %zu bytes of files%s%s\n", real,
                    !read ? "not read" : first.formatted ? "formatted" : "blank", first.folders.size(), bytes, why.empty() ? "" : ": ",
                    why.c_str());
    }
}

void FileTests()
{
    std::string why;
    SaveFile::Save save{1, Now, SampleCard()};
    const std::vector<uint8_t> bytes = SaveFile::Encode(save);
    SaveFile::Save back;
    CHECK(SaveFile::Decode(bytes, back, why) && back.game == 1 && back.savedAt == Now && back.card == save.card);
    CHECK(std::memcmp(bytes.data(), "OBSAVE\x1A\n", 8) == 0 && bytes[8] == 1 && bytes[12] == 1 && bytes[24] == 1 && bytes[36] == 2);
    CHECK(SaveFile::Encode(back) == bytes);

    // A blank card and an empty formatted one are saves too
    SaveFile::Save blank{2, Now, {}};
    CHECK(SaveFile::Decode(SaveFile::Encode(blank), back, why) && back.card == blank.card && back.game == 2);

    // A small save, cut at every length and with every byte changed in turn: always refused, never read as something else
    SaveFile::Save small{1, Now, {}};
    small.card.formatted = true;
    small.card.folders.push_back({"A", 0x8427, {}, {}, {{"a", 0x8497, {}, {}, Pattern(300, 1)}, {"b", 0x8497, {}, {}, {}}}});
    const std::vector<uint8_t> whole = SaveFile::Encode(small);
    CHECK(SaveFile::Decode(whole, back, why));
    int accepted = 0;
    for (size_t cut = 0; cut < whole.size(); cut++)
    {
        accepted += SaveFile::Decode(std::vector<uint8_t>(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut)), back, why);
    }
    for (size_t at = 0; at < whole.size(); at++)
    {
        std::vector<uint8_t> changed = whole;
        changed[at] ^= 0x40;
        accepted += SaveFile::Decode(changed, back, why);
    }
    CHECK(accepted == 0);
    std::vector<uint8_t> longer = whole;
    longer.push_back(0);
    CHECK(!SaveFile::Decode(longer, back, why));
    // Another version says so
    std::vector<uint8_t> newer = whole;
    newer[8] = 2;
    CHECK(!SaveFile::Decode(newer, back, why) && why.find("version 2") != std::string::npos);
}

void SafetyTests(const fs::path& folder)
{
    std::string why;
    const fs::path path = folder / "Save 1.obsave";
    const SaveFile::Save first{1, Now, SampleCard(1)}, second{1, Now + 60, SampleCard(2)};
    SaveFile::Save back;
    CHECK(SaveFile::Store(path, first, why) && SaveFile::Load(path, back, why) && back.card == first.card);
    CHECK(!fs::exists(folder / "Save 1.obsave.tmp"));

    // A name a card cannot hold is not written at all
    SaveFile::Save longName = first;
    longName.card.folders[0].files[0].name = std::string(40, 'n');
    CHECK(!SaveFile::Store(folder / "x.obsave", longName, why) && !fs::exists(folder / "x.obsave") && !why.empty());

    // A write that died part way left a temporary file: the save is untouched, the slot list does not show it, and the next
    // write replaces it
    WriteFile(folder / "Save 1.obsave.tmp", Pattern(5000, 9));
    CHECK(SaveFile::Load(path, back, why) && back.card == first.card);
    CHECK(SaveSlots::List(folder) == std::vector<std::string>{"Save 1"});
    CHECK(SaveFile::Store(path, second, why) && SaveFile::Load(path, back, why) && back.card == second.card);
    CHECK(!fs::exists(folder / "Save 1.obsave.tmp"));

    // A write that cannot be made (the temporary file's name is taken by a folder) fails, says why, and leaves the save as it was
    const std::vector<uint8_t> before = ReadFile(path);
    fs::create_directory(folder / "Save 1.obsave.tmp");
    CHECK(!SaveFile::Store(path, first, why) && !why.empty());
    CHECK(ReadFile(path) == before);
    fs::remove(folder / "Save 1.obsave.tmp");
    // ... and so does one whose folder cannot be made
    CHECK(!SaveFile::WriteSafely(path / "under a file" / "x", before, why) && ReadFile(path) == before);

#ifndef _WIN32
    // The real thing: a process that saves over and over is killed at a random moment, twenty times. Whatever moment that was,
    // the save file is whole and is one of the saves written
    const fs::path crash = folder / "Crash.obsave";
    CHECK(SaveFile::Store(crash, first, why));
    int whole = 0, tries = 20;
    for (int n = 0; n < tries; n++)
    {
        const pid_t child = fork();
        if (child == 0)
        {
            std::string ignored;
            for (int i = 0;; i++)
            {
                SaveFile::Store(crash, i % 2 ? first : second, ignored);
            }
        }
        usleep(static_cast<useconds_t>(3000 + (n * 7919) % 40000));
        kill(child, SIGKILL);
        int status = 0;
        waitpid(child, &status, 0);
        whole += SaveFile::Load(crash, back, why) && (back.card == first.card || back.card == second.card);
    }
    CHECK(whole == tries);
    fs::remove(folder / "Crash.obsave.tmp");
    fs::remove(crash);
#endif
}

void SlotTests(const fs::path& root)
{
    std::string why, slot;
    const fs::path folder = root / "File 1" / "Profile 1";
    const fs::path cards = root / "memcards";
    fs::create_directories(cards);

    // No card image: nothing to import, said once
    CHECK(SaveSlots::List(folder).empty());
    CHECK(SaveSlots::ImportOnce(cards / "port0.ps2", folder, 1, Now, slot, why) == SaveSlots::Import::NothingToImport);
    CHECK(SaveSlots::ImportOnce(cards / "port0.ps2", folder, 1, Now, slot, why) == SaveSlots::Import::DoneBefore);
    fs::remove(folder / "imported.txt");

    // A damaged card image is not imported, is not marked done, and is tried again; a slot is never made from it
    WriteFile(cards / "port0.ps2", Pattern(SaveCard::ImageBytes, 1));
    CHECK(SaveSlots::ImportOnce(cards / "port0.ps2", folder, 1, Now, slot, why) == SaveSlots::Import::Failed && !why.empty());
    CHECK(!fs::exists(folder / "imported.txt") && SaveSlots::List(folder).empty());

    // The card image the game used before: its saves become "Memory card.obsave", the image is not changed by a byte (or its
    // time), and the import happens once
    std::vector<uint8_t> image;
    const SaveCard::Card sample = SampleCard();
    CHECK(SaveCard::Build(sample, image, why));
    WriteFile(cards / "port0.ps2", image);
    const fs::file_time_type cardTime = fs::last_write_time(cards / "port0.ps2");
    CHECK(SaveSlots::ImportOnce(cards / "port0.ps2", folder, 1, Now, slot, why) == SaveSlots::Import::Imported && slot == "Memory card");
    CHECK(ReadFile(cards / "port0.ps2") == image && fs::last_write_time(cards / "port0.ps2") == cardTime);
    SaveFile::Save back;
    CHECK(SaveFile::Load(SaveSlots::Path(folder, "Memory card"), back, why) && back.card == sample && back.game == 1 && back.savedAt == Now);
    CHECK(SaveSlots::ImportOnce(cards / "port0.ps2", folder, 1, Now, slot, why) == SaveSlots::Import::DoneBefore);
    CHECK(SaveSlots::List(folder) == std::vector<std::string>{"Memory card"});
    // A blank card image has nothing to import
    const fs::path second = root / "File 1" / "Profile 2";
    std::vector<uint8_t> blankImage;
    CHECK(SaveCard::Build(SaveCard::Card{}, blankImage, why));
    WriteFile(cards / "blank.ps2", blankImage);
    CHECK(SaveSlots::ImportOnce(cards / "blank.ps2", second, 1, Now, slot, why) == SaveSlots::Import::NothingToImport);
    CHECK(SaveSlots::List(second).empty());

    // A card brought in by hand never takes an existing slot's name
    CHECK(SaveSlots::ImportCard(cards / "port0.ps2", folder, "Memory card", 1, Now, slot, why) && slot == "Memory card 2");
    CHECK(!SaveSlots::ImportCard(cards / "missing.ps2", folder, "Memory card", 1, Now, slot, why));

    // New slots, as many as wanted; a taken name is refused
    for (int n = 1; n <= 40; n++)
    {
        CHECK(SaveSlots::NewSlot(folder, SaveSlots::FreeName(folder, "Save"), 1, Now, why));
    }
    CHECK(SaveSlots::List(folder).size() == 42 && SaveSlots::FreeName(folder, "Save") == "Save 41");
    CHECK(!SaveSlots::NewSlot(folder, "Save", 1, Now, why));
    CHECK(SaveFile::Load(SaveSlots::Path(folder, "Save 7"), back, why) && back.card.formatted && back.card.folders.empty());

    // Playing from a slot: the slot as the game's card image, the game writes the card, the saves go back into the slot
    const fs::path work = root / "work" / "card.ps2";
    CHECK(SaveSlots::SlotToImage(SaveSlots::Path(folder, "Save 7"), work, why));
    SaveCard::Card onCard;
    CHECK(SaveCard::Read(ReadFile(work), onCard, why) && onCard.formatted && onCard.folders.empty());
    bool wrote = true;
    CHECK(SaveSlots::ImageToSlot(work, SaveSlots::Path(folder, "Save 7"), 1, Now + 5, wrote, why) && !wrote); // nothing changed
    WriteFile(work, image);                                                                                  // "the game saved"
    CHECK(SaveSlots::ImageToSlot(work, SaveSlots::Path(folder, "Save 7"), 1, Now + 5, wrote, why) && wrote);
    CHECK(SaveFile::Load(SaveSlots::Path(folder, "Save 7"), back, why) && back.card == sample && back.savedAt == Now + 5);
    // A card caught half written (it does not read) leaves the slot exactly as it was
    const std::vector<uint8_t> slotBefore = ReadFile(SaveSlots::Path(folder, "Save 7"));
    std::vector<uint8_t> torn = image;
    std::memset(torn.data() + size_t(FatPage) * RawPage, 0, 512);
    WriteFile(work, torn);
    CHECK(!SaveSlots::ImageToSlot(work, SaveSlots::Path(folder, "Save 7"), 1, Now + 9, wrote, why) && !wrote && !why.empty());
    CHECK(ReadFile(SaveSlots::Path(folder, "Save 7")) == slotBefore);
    CHECK(!SaveSlots::SlotToImage(SaveSlots::Path(folder, "No such save"), work, why));
    CHECK(ReadFile(work) == torn); // (and a slot that is not there does not touch the image)

    // Backups: a dated copy; not again while nothing changed; the oldest go past the number kept; another slot's are not mixed in
    bool made = false;
    CHECK(SaveSlots::BackUp(folder, "Save 7", Now, 3, made, why) && made);
    CHECK(SaveSlots::BackUp(folder, "Save 7", Now + 1, 3, made, why) && !made);
    CHECK(SaveSlots::BackUp(folder, "Save", Now + 1, 3, made, why) && made);
    for (int n = 2; n <= 5; n++)
    {
        SaveFile::Save changed{1, Now + n, SampleCard(static_cast<uint8_t>(n))};
        CHECK(SaveFile::Store(SaveSlots::Path(folder, "Save 7"), changed, why));
        CHECK(SaveSlots::BackUp(folder, "Save 7", Now + n, 3, made, why) && made);
    }
    CHECK(SaveSlots::Backups(folder, "Save 7").size() == 3 && SaveSlots::Backups(folder, "Save").size() == 1);
    CHECK(SaveSlots::List(folder).size() == 42); // backups are not slots
    // The newest backup put back over a save that has since changed; the changed one is itself kept, so nothing is lost
    SaveFile::Save later{1, Now + 100, SampleCard(77)};
    CHECK(SaveFile::Store(SaveSlots::Path(folder, "Save 7"), later, why));
    std::string restored;
    CHECK(SaveSlots::RestoreNewest(folder, "Save 7", Now + 101, restored, why));
    CHECK(SaveFile::Load(SaveSlots::Path(folder, "Save 7"), back, why) && back.card == SampleCard(5));
    CHECK(SaveSlots::Backups(folder, "Save 7").size() == 4);
    CHECK(SaveFile::Load(SaveSlots::Backups(folder, "Save 7").back(), back, why) && back.card == later.card);
    // A damaged save is not backed up (it must not push a good backup out), and putting back repairs it
    WriteFile(SaveSlots::Path(folder, "Save 7"), Pattern(999, 1));
    CHECK(!SaveSlots::BackUp(folder, "Save 7", Now + 200, 3, made, why) && !made && SaveSlots::Backups(folder, "Save 7").size() == 4);
    CHECK(SaveSlots::RestoreNewest(folder, "Save 7", Now + 201, restored, why));
    CHECK(SaveFile::Load(SaveSlots::Path(folder, "Save 7"), back, why) && back.card == later.card);
    CHECK(!SaveSlots::RestoreNewest(folder, "Save 9", Now, restored, why) && why.find("no backup") != std::string::npos);
    CHECK(SaveSlots::Stamp(Now).size() == 19);
}
}

int main()
{
    const fs::path root = fs::temp_directory_path() / ("save_files_test_" + std::to_string(getpid()));
    fs::remove_all(root);
    fs::create_directories(root / "safety");
    CardTests();
    FileTests();
    SafetyTests(root / "safety");
    SlotTests(root);
    fs::remove_all(root);
    std::printf(g_failures == 0 ? "save_files_test: ok\n" : "save_files_test: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
