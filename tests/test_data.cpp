// Bi-Fi 2 source port – tests for the data layer.
// Tests with original files need the environment variable BIFI_DATA (folder with BIFI.PAK);
// without it they are skipped. No original data is part of the repository.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdlib>
#include <filesystem>
#include <string>

#include "data/crc32.h"
#include "data/dosexe.h"
#include "data/manifest.h"
#include "data/pak.h"
#include "data/rib.h"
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

} // namespace

TEST("crc32 check value")
{
    const char s[] = "123456789";
    CHECK_EQ(crc32(Bytes(reinterpret_cast<const std::uint8_t*>(s), 9)), 0xCBF43926u);
}

TEST("pak lists all entries")
{
    const auto& a = archive();
    CHECK_EQ(a.entries().size(), pak_manifest().size());
    CHECK_EQ(check_manifest(a), std::string());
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

TEST("rib and fgroup reproduce the reference resources")
{
    // CRC-32 of the unpacked files (reference: tools/extract/rib.py, verified against the
    // original unpacker by emulation, tests/re/test_rib_vs_original.py).
    struct Ref {
        const char* name;
        std::size_t size;
        std::uint32_t crc;
    } refs[] = {
        {"RESOURCE/CMBMOU.DAT", 15500, 0x589a1c36}, {"RESOURCE/PANELS.DAT", 40538, 0x252a280f},
        {"RESOURCE/PLAYER.DAT", 27652, 0x4b311817}, {"RESOURCE/DIALOG.DAT", 11688, 0x9f58b0f3},
        {"RESOURCE/PSMDRV.DAT", 29784, 0x3a0da5ef}, {"RESOURCE/PSMP2L.DAT", 339076, 0x13a396be},
    };
    for (const auto& r : refs) {
        auto d = rib_unpack_file(archive().read(r.name));
        CHECK_EQ(d.size(), r.size);
        CHECK_EQ(crc32(d), r.crc);
    }
    FGroup rooms(archive().read("RESOURCE/BFROOM.DAT"));
    CHECK_EQ(rooms.size(), std::size_t(91));
    CHECK(rooms.is_null(0));
    std::uint32_t chain = 0;
    for (std::size_t i = 0; i < rooms.size(); ++i)
        chain = crc32(rooms.get(i), chain);
    CHECK_EQ(chain, 0x65a8010au);
    auto room1 = rooms.get(1);
    CHECK_EQ(crc32(room1), 0x01e025fbu);
    CHECK_EQ(memgroup_entries(room1).size(), std::size_t(6)); // NOD ANI OMP DLG MBX RDO
}

#include "core/dosmem.h"

TEST("xp01 loads into dos memory like DOSBox (PSP 0814h)")
{
    DosImage img = unpack_game_exe(archive().read("XP01.EXE"));
    bifi::core::DosMemory mem;
    mem.load_program(img);
    const std::uint16_t ds = bifi::core::ghidra_seg(0x350A);
    CHECK_EQ(ds, 0x2D2E);
    // DS:0B12 = path of CMBMOU.DAT (sys_init); compare only the length, not the text.
    std::size_t n = 0;
    while (mem.u8(ds, static_cast<std::uint16_t>(0x0B12 + n)))
        ++n;
    CHECK_EQ(n, std::size_t(19));
    // Relocated far pointer: status line format table DS:116A points into DGROUP.
    CHECK_EQ(mem.ptr(ds, 0x116E).seg, ds);
    // Room table at 3181:0007, relocated handler pointer of room 4 (+2C) -> code segment 20BC.
    auto room4 = mem.ptr(bifi::core::ghidra_seg(0x3181), static_cast<std::uint16_t>(0x0007 + 4 * 0x44 + 0x2C));
    CHECK_EQ(room4.seg, bifi::core::ghidra_seg(0x20BC));
    CHECK_EQ(room4.off, 0x0196);
}
