// Bi-Fi 2 source port – load image of the original DOS executables.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

#include "data/bytes.h"

namespace bifi::data {

// Unpacked load image of XP00/XP01/PSMCFG4. Addresses in docs/ ("Ghidra" SSSS:OOOO)
// map to image offset (SSSS - 0x1000) * 16 + OOOO.
struct DosImage {
    std::vector<std::uint8_t> image;
    std::vector<std::uint32_t> relocations; // linear image offsets of segment fixups
    std::uint16_t ip = 0, cs = 0, sp = 0, ss = 0;

    Bytes at(std::uint16_t ghidra_seg, std::uint16_t off, std::size_t len) const;
};

// Remove the PARSEC envelope and decompress the LZEXE 0.91 program inside
// (docs/BINARY.md). Throws DataError for anything unexpected.
DosImage unpack_game_exe(Bytes exe_file);

} // namespace bifi::data
