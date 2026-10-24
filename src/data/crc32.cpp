// Bi-Fi 2 source port – CRC-32 (IEEE 802.3, as used by PKZIP).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/crc32.h"

#include <array>

namespace bifi::data {

namespace {

constexpr std::array<std::uint32_t, 256> make_table()
{
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        t[i] = c;
    }
    return t;
}

constexpr auto kTable = make_table();

} // namespace

std::uint32_t crc32(Bytes data, std::uint32_t crc)
{
    crc = ~crc;
    for (std::uint8_t b : data)
        crc = kTable[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

} // namespace bifi::data
