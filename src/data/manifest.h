// Bi-Fi 2 source port – expected contents of the original installer archive.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

#include "data/pak.h"

namespace bifi::data {

struct ManifestEntry {
    const char* name;
    std::uint32_t size;
    std::uint32_t crc;
};

// BIFI.PAK of the 1994 release (docs/formats/pak.md).
std::span<const ManifestEntry> pak_manifest();

// Checks that the archive contains every expected entry with the right size and CRC
// (metadata only, nothing is unpacked). Returns an empty string or a description of
// the first problem.
std::string check_manifest(const PakArchive& pak);

} // namespace bifi::data
