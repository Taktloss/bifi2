// Bi-Fi 2 source port – reader for the original installer archive BIFI.PAK.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/pak.h"

#include <algorithm>
#include <cctype>
#include <fstream>

#include "data/crc32.h"
#include "data/implode.h"

namespace bifi::data {

namespace {

// orig: INSTALL.EXE 1213:0253 – XOR words applied to every 32-byte block of the read
// buffer (docs/formats/pak.md); the key repeats from file offset 0.
constexpr std::uint16_t kKeyWords[16] = {
    0x4172, 0x7449, 0x6E73, 0x7461, 0x6C6C, 0x2028, 0x4329, 0x2031,
    0x3939, 0x3320, 0x5065, 0x7465, 0x7220, 0x5361, 0x6261, 0x7468,
};

bool iequal(std::string_view a, std::string_view b)
{
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::toupper(static_cast<unsigned char>(x)) ==
                      std::toupper(static_cast<unsigned char>(y));
           });
}

} // namespace

PakArchive PakArchive::open(const std::filesystem::path& file)
{
    std::ifstream f(file, std::ios::binary);
    if (!f)
        throw DataError("cannot open " + file.string());
    std::vector<std::uint8_t> raw((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
    return from_memory(std::move(raw));
}

PakArchive PakArchive::from_memory(std::vector<std::uint8_t> raw)
{
    PakArchive a;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        std::uint16_t w = kKeyWords[(i & 31) >> 1];
        raw[i] ^= static_cast<std::uint8_t>((i & 1) ? w >> 8 : w);
    }
    a.data_ = std::move(raw);
    Bytes d(a.data_);
    std::size_t p = 0;
    // Local headers ("PK\3\4") until the central directory ("PK\1\2") or the end record.
    while (p + 30 <= d.size() && rd32(d, p) == 0x04034B50) {
        Entry e;
        e.flags = rd16(d, p + 6);
        e.method = rd16(d, p + 8);
        e.crc = rd32(d, p + 14);
        e.packed_size = rd32(d, p + 18);
        e.size = rd32(d, p + 22);
        std::uint16_t name_len = rd16(d, p + 26), extra_len = rd16(d, p + 28);
        if (p + 30 + name_len + extra_len > d.size())
            throw DataError("BIFI.PAK: truncated local header");
        e.name.assign(reinterpret_cast<const char*>(&d[p + 30]), name_len);
        e.data_offset = p + 30 + name_len + extra_len;
        if (e.data_offset + e.packed_size > d.size())
            throw DataError("BIFI.PAK: entry " + e.name + " is truncated");
        p = e.data_offset + e.packed_size;
        a.entries_.push_back(std::move(e));
    }
    if (a.entries_.empty())
        throw DataError("BIFI.PAK: not an archive of the expected format");
    return a;
}

const PakArchive::Entry* PakArchive::find(std::string_view name) const
{
    for (const auto& e : entries_)
        if (iequal(e.name, name))
            return &e;
    return nullptr;
}

std::vector<std::uint8_t> PakArchive::read(const Entry& e) const
{
    Bytes packed = Bytes(data_).subspan(e.data_offset, e.packed_size);
    std::vector<std::uint8_t> out;
    switch (e.method) {
    case 0:
        out.assign(packed.begin(), packed.end());
        break;
    case 6:
        out = explode(packed, e.flags, e.size);
        break;
    default:
        throw DataError("BIFI.PAK: unsupported compression method for " + e.name);
    }
    if (out.size() != e.size || crc32(out) != e.crc)
        throw DataError("BIFI.PAK: checksum error in " + e.name);
    return out;
}

std::vector<std::uint8_t> PakArchive::read(std::string_view name) const
{
    const Entry* e = find(name);
    if (!e)
        throw DataError("BIFI.PAK: missing entry " + std::string(name));
    return read(*e);
}

} // namespace bifi::data
