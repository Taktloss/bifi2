// Bi-Fi 2 source port – RIB decompression and the FGROUP / memory-group containers.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/rib.h"

#include <cstring>

namespace bifi::data {

namespace {

constexpr std::uint8_t kRibMagic[4] = {'R', 'I', 'B', 0};

bool starts_with(Bytes d, const void* magic, std::size_t n)
{
    return d.size() >= n && std::memcmp(d.data(), magic, n) == 0;
}

} // namespace

std::vector<std::uint8_t> rib_unpack(Bytes packed, std::size_t unpacked_size)
{
    if (packed.size() == unpacked_size)
        return {packed.begin(), packed.end()};
    // One shared buffer: packed data at the start, written from the end downwards.
    std::vector<std::uint8_t> buf(std::max(unpacked_size, packed.size()));
    std::memcpy(buf.data(), packed.data(), packed.size());
    std::ptrdiff_t si = static_cast<std::ptrdiff_t>(packed.size()) - 1; // next byte to read
    std::ptrdiff_t di = static_cast<std::ptrdiff_t>(unpacked_size) - 1; // next byte to write

    auto rd = [&]() -> unsigned {
        if (si < 0)
            throw DataError("RIB: data underflow");
        return buf[static_cast<std::size_t>(si--)];
    };
    // "dec si; lodsw" with DF=1: word from the two bytes below the current position.
    auto rd_word = [&]() -> unsigned {
        if (si < 1)
            throw DataError("RIB: data underflow");
        unsigned w = buf[static_cast<std::size_t>(si - 1)] | buf[static_cast<std::size_t>(si)] << 8;
        si -= 2;
        return w;
    };
    auto put = [&](std::uint8_t v) {
        if (di < 0)
            throw DataError("RIB: output overflow");
        buf[static_cast<std::size_t>(di--)] = v;
    };

    while (di >= 0 && si < di) {
        unsigned c = rd();
        unsigned hi = c >> 4;
        std::size_t count = 0, dist = 0;
        if (hi >= 6) {          // copy, length (c >> 4) - 2, distance 12 bit + 2
            count = hi - 2;
            dist = ((c & 0x0F) << 8 | rd()) + 2;
        } else if (hi == 5) {   // copy, length byte + 14, distance 12 bit + 2
            unsigned lo = rd();
            count = rd() + 0x0E;
            dist = ((c & 0x0F) << 8 | lo) + 2;
        } else if (hi == 4) {
            if (c == 0x40) {    // literal, length = word
                count = rd_word();
                while (count--)
                    put(static_cast<std::uint8_t>(rd()));
                continue;
            }
            if (c == 0x41) {    // copy, distance = word, length = word
                dist = rd_word();
                count = rd_word();
            } else if (c == 0x42) { // copy, distance = word, length = byte + 17
                dist = rd_word();
                count = rd() + 0x11;
            } else {            // 43..4F: copy, length (c & F) + 1, distance = 2 bytes (high first)
                count = (c & 0x0F) + 1;
                dist = rd() << 8;
                dist |= rd();
            }
        } else {
            if (hi == 3)        // literal, length ((c & F) << 8 | byte) + 17
                count = ((c & 0x0F) << 8 | rd()) + 0x11;
            else if (hi == 2)   // literal, length (c & F) + 1
                count = (c & 0x0F) + 1;
            if (hi >= 2) {
                while (count--)
                    put(static_cast<std::uint8_t>(rd()));
                continue;
            }
            // fill: 1X length ((c & F) << 8 | byte) + 20, 0X length c + 4; value = next byte
            count = hi == 1 ? ((c & 0x0F) << 8 | rd()) + 0x14 : c + 4;
            auto v = static_cast<std::uint8_t>(rd());
            while (count--)
                put(v);
            continue;
        }
        // Copy from already written data above the write position, byte by byte (overlap ok).
        std::size_t src = static_cast<std::size_t>(di) + dist;
        while (count--) {
            if (src >= buf.size())
                throw DataError("RIB: invalid copy distance");
            put(buf[src--]);
        }
    }
    buf.resize(unpacked_size);
    return buf;
}

std::vector<std::uint8_t> rib_unpack_file(Bytes data)
{
    if (!starts_with(data, kRibMagic, 4))
        return {data.begin(), data.end()};
    return rib_unpack(data.subspan(8), rd32(data, 4));
}

FGroup::FGroup(std::vector<std::uint8_t> file) : data_(std::move(file))
{
    Bytes d(data_);
    if (starts_with(d, kRibMagic, 4))
        throw DataError("FGROUP: packed group is rejected (as in the original)");
    const std::size_t head = std::min<std::size_t>(d.size(), 0x1400) / 4;
    std::size_t n = 0;
    while (n < head && rd32(d, 4 * n) != 0)
        ++n;
    if (n == 0 || n == head)
        throw DataError("not an FGROUP file");
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t off = rd32(d, 4 * i), size = rd32(d, 4 * (n + 1 + i)), unpacked = 0;
        if (off + static_cast<std::uint64_t>(size) > d.size())
            throw DataError("FGROUP: entry beyond end of file");
        if (size < 8) {
            size = 0;
        } else if (starts_with(d.subspan(off), "NULL", 4)) {
            off = size = 0;
        } else if (starts_with(d.subspan(off), kRibMagic, 4)) {
            unpacked = rd32(d, off + 4);
            off += 8;
            size -= 8;
        }
        offset_.push_back(off);
        size_.push_back(size);
        unpacked_.push_back(unpacked);
    }
}

std::vector<std::uint8_t> FGroup::get(std::size_t i) const
{
    Bytes raw = Bytes(data_).subspan(offset_.at(i), size_.at(i));
    if (unpacked_[i])
        return rib_unpack(raw, unpacked_[i]);
    return {raw.begin(), raw.end()};
}

std::vector<Bytes> memgroup_entries(Bytes group)
{
    std::size_t n = 0;
    while (rd32(group, 4 * n) != 0)
        ++n;
    std::vector<Bytes> out;
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t off = rd32(group, 4 * i), size = rd32(group, 4 * (n + 1 + i));
        if (off + static_cast<std::uint64_t>(size) > group.size())
            throw DataError("memory group: entry beyond end");
        Bytes e = group.subspan(off, size);
        out.push_back(starts_with(e, "NULLPTR", 7) ? Bytes() : e);
    }
    return out;
}

} // namespace bifi::data
