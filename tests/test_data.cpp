// Bi-Fi 2 source port – tests for the data layer.
// Tests with original files need the environment variable BIFI_DATA (folder with BIFI.PAK);
// without it they are skipped. No original data is part of the repository.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdlib>
#include <filesystem>
#include <string>

#include "data/crc32.h"
#include "data/dosexe.h"
#include "data/pak.h"
#include "test.h"

using namespace bifi::data;

namespace {

std::filesystem::path data_dir()
{
    const char* d = std::getenv("BIFI_DATA");
    if (!d || !*d)
        SKIP("BIFI_DATA not set");
    return d;
}

const PakArchive& archive()
{
    static PakArchive a = PakArchive::open(data_dir() / "BIFI.PAK");
    return a;
}

// Archive contents (docs/formats/pak.md).
struct Expected {
    const char* name;
    std::uint32_t size, crc;
};
constexpr Expected kEntries[] = {
    {"BIFI.DOK", 3520, 0x6a348688},           {"LIESMICH.DOK", 926, 0x68d02958},
    {"PSMCFG4.EXE", 11175, 0xc00814b6},       {"XP00.EXE", 33031, 0x34c7034c},
    {"XP01.EXE", 84727, 0x11361bf0},          {"RESOURCE/BFROOM.DAT", 718078, 0x444827f3},
    {"RESOURCE/CMBMOU.DAT", 2967, 0x5bebff97}, {"RESOURCE/DIALOG.DAT", 7390, 0xc3a0c772},
    {"RESOURCE/INTROS.DAT", 122331, 0x2f091c4c}, {"RESOURCE/PANELS.DAT", 14094, 0x8ef2f16a},
    {"RESOURCE/PLAYER.DAT", 5025, 0x595dd5d1}, {"RESOURCE/PRGVER.DAT", 188, 0x9270b264},
    {"RESOURCE/PSMDRV.DAT", 19235, 0x1b86acf9}, {"RESOURCE/PSMP2L.DAT", 339076, 0x13a396be},
};

} // namespace

TEST("crc32 check value")
{
    const char s[] = "123456789";
    CHECK_EQ(crc32(Bytes(reinterpret_cast<const std::uint8_t*>(s), 9)), 0xCBF43926u);
}

TEST("pak lists all entries")
{
    const auto& a = archive();
    CHECK_EQ(a.entries().size(), std::size(kEntries));
    for (const auto& e : kEntries) {
        const auto* x = a.find(e.name);
        CHECK(x != nullptr);
        CHECK_EQ(x->size, e.size);
        CHECK_EQ(x->crc, e.crc);
    }
    CHECK(a.find("resource/bfroom.dat") != nullptr); // case-insensitive
}

TEST("pak unpacks every entry with correct crc")
{
    const auto& a = archive();
    for (const auto& e : a.entries()) {
        auto d = a.read(e); // throws on checksum error
        CHECK_EQ(d.size(), e.size);
    }
}

TEST("game executables unpack to the reference images")
{
    // Image size, CRC-32 of the image, number of relocations (reference: deark + emulation,
    // docs/BINARY.md).
    struct Ref {
        const char* name;
        std::size_t size;
        std::uint32_t crc;
        std::size_t relocs;
    } refs[] = {
        {"XP00.EXE", 62592, 0x98f40ecd, 583},
        {"XP01.EXE", 164576, 0xe85e97ff, 3102},
        {"PSMCFG4.EXE", 16464, 0x526437cd, 258},
    };
    for (const auto& r : refs) {
        auto file = archive().read(r.name);
        DosImage img = unpack_game_exe(file);
        CHECK_EQ(img.image.size(), r.size);
        CHECK_EQ(crc32(img.image), r.crc);
        CHECK_EQ(img.relocations.size(), r.relocs);
    }
}
