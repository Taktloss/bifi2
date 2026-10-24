// Bi-Fi 2 source port – reader for the original installer archive BIFI.PAK.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "data/bytes.h"

namespace bifi::data {

// BIFI.PAK = PKZIP 1.x archive XORed with a 32-byte key (docs/formats/pak.md).
// Entries are read from the local headers; the central directory ends the scan,
// as in the original installer.
class PakArchive {
public:
    struct Entry {
        std::string name;        // as stored, '/' separated (e.g. "RESOURCE/BFROOM.DAT")
        std::uint16_t flags = 0;
        std::uint16_t method = 0; // 0 stored, 6 imploded
        std::uint32_t crc = 0;
        std::uint32_t packed_size = 0;
        std::uint32_t size = 0;
        std::size_t data_offset = 0;
    };

    static PakArchive open(const std::filesystem::path& file);
    static PakArchive from_memory(std::vector<std::uint8_t> encrypted);

    const std::vector<Entry>& entries() const { return entries_; }
    // Case-insensitive lookup; nullptr if missing.
    const Entry* find(std::string_view name) const;
    // Unpacks and checks the CRC; throws DataError on any problem.
    std::vector<std::uint8_t> read(const Entry& e) const;
    std::vector<std::uint8_t> read(std::string_view name) const;

private:
    std::vector<std::uint8_t> data_; // decrypted archive
    std::vector<Entry> entries_;
};

} // namespace bifi::data
