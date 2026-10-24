// Bi-Fi 2 source port – expected contents of the original installer archive.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/manifest.h"

#include <cstdio>

namespace bifi::data {

namespace {

constexpr ManifestEntry kEntries[] = {
    {"BIFI.DOK", 3520, 0x6a348688},
    {"LIESMICH.DOK", 926, 0x68d02958},
    {"PSMCFG4.EXE", 11175, 0xc00814b6},
    {"XP00.EXE", 33031, 0x34c7034c},
    {"XP01.EXE", 84727, 0x11361bf0},
    {"RESOURCE/BFROOM.DAT", 718078, 0x444827f3},
    {"RESOURCE/CMBMOU.DAT", 2967, 0x5bebff97},
    {"RESOURCE/DIALOG.DAT", 7390, 0xc3a0c772},
    {"RESOURCE/INTROS.DAT", 122331, 0x2f091c4c},
    {"RESOURCE/PANELS.DAT", 14094, 0x8ef2f16a},
    {"RESOURCE/PLAYER.DAT", 5025, 0x595dd5d1},
    {"RESOURCE/PRGVER.DAT", 188, 0x9270b264},
    {"RESOURCE/PSMDRV.DAT", 19235, 0x1b86acf9},
    {"RESOURCE/PSMP2L.DAT", 339076, 0x13a396be},
};

} // namespace

std::span<const ManifestEntry> pak_manifest()
{
    return kEntries;
}

std::string check_manifest(const PakArchive& pak)
{
    for (const auto& m : kEntries) {
        const auto* e = pak.find(m.name);
        if (!e)
            return std::string("missing file ") + m.name;
        if (e->size != m.size || e->crc != m.crc) {
            char buf[160];
            std::snprintf(buf, sizeof buf, "%s differs from the known release (size %u, CRC %08x)",
                          m.name, static_cast<unsigned>(e->size), static_cast<unsigned>(e->crc));
            return buf;
        }
    }
    return {};
}

} // namespace bifi::data
