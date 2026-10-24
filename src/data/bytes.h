// Bi-Fi 2 source port – little-endian helpers and the common data error.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

namespace bifi::data {

using Bytes = std::span<const std::uint8_t>;

// Thrown for missing, damaged or unexpected original data.
class DataError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

inline std::uint16_t rd16(Bytes b, std::size_t off)
{
    if (off + 2 > b.size())
        throw DataError("read beyond end of data");
    return static_cast<std::uint16_t>(b[off] | b[off + 1] << 8);
}

inline std::uint32_t rd32(Bytes b, std::size_t off)
{
    return rd16(b, off) | static_cast<std::uint32_t>(rd16(b, off + 2)) << 16;
}

} // namespace bifi::data
