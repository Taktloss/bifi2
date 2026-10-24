// Bi-Fi 2 source port – PKZIP "Implode" (method 6) decoder.
// Written from the public PKWARE APPNOTE description; not derived from game code.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/implode.h"

#include <algorithm>
#include <array>
#include <numeric>

namespace bifi::data {

namespace {

// LSB-first bit reader; reading past the end yields zero bits (the last code may
// end inside the final byte).
class BitReader {
public:
    explicit BitReader(Bytes d) : d_(d) {}

    unsigned get(unsigned n)
    {
        while (count_ < n) {
            std::uint32_t b = pos_ < d_.size() ? d_[pos_] : 0;
            ++pos_;
            buf_ |= b << count_;
            count_ += 8;
        }
        unsigned v = buf_ & ((1u << n) - 1);
        buf_ >>= n;
        count_ -= n;
        return v;
    }

    bool exhausted() const { return pos_ > d_.size() + 4; }

private:
    Bytes d_;
    std::size_t pos_ = 0;
    std::uint32_t buf_ = 0;
    unsigned count_ = 0;
};

// Shannon-Fano tree: for each code length, the (code, value) pairs.
struct Tree {
    std::array<std::vector<std::pair<std::uint16_t, std::uint16_t>>, 17> by_len;
};

// Tree description: one byte (number of following bytes - 1), then bytes with
// high nibble = repeat count - 1 and low nibble = bit length - 1.
Tree read_tree(Bytes in, std::size_t& pos, unsigned count)
{
    if (pos >= in.size())
        throw DataError("implode: truncated tree");
    unsigned nbytes = in[pos++] + 1u;
    std::vector<std::uint8_t> len;
    for (unsigned i = 0; i < nbytes; ++i) {
        if (pos >= in.size())
            throw DataError("implode: truncated tree");
        std::uint8_t x = in[pos++];
        len.insert(len.end(), (x >> 4) + 1u, static_cast<std::uint8_t>((x & 15) + 1));
    }
    if (len.size() != count)
        throw DataError("implode: tree has wrong number of entries");

    // Sort values by ascending bit length (stable), then assign codes from the
    // longest entry upwards: code += increment; increment = 1 << (16 - length).
    std::vector<unsigned> order(count);
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(),
                     [&](unsigned a, unsigned b) { return len[a] < len[b]; });
    Tree t;
    std::uint16_t code = 0, inc = 0;
    unsigned last = 0;
    for (unsigned i = count; i-- > 0;) {
        unsigned v = order[i];
        code = static_cast<std::uint16_t>(code + inc);
        if (len[v] != last) {
            last = len[v];
            inc = static_cast<std::uint16_t>(1u << (16 - last));
        }
        t.by_len[last].push_back({static_cast<std::uint16_t>(code >> (16 - last)),
                                  static_cast<std::uint16_t>(v)});
    }
    return t;
}

// Codes are read most significant bit first from the LSB-first bit stream.
unsigned decode(BitReader& br, const Tree& t)
{
    unsigned code = 0;
    for (unsigned l = 1; l <= 16; ++l) {
        code = code << 1 | br.get(1);
        for (const auto& [c, v] : t.by_len[l])
            if (c == code)
                return v;
    }
    throw DataError("implode: invalid code");
}

} // namespace

std::vector<std::uint8_t> explode(Bytes in, std::uint16_t flags, std::size_t unpacked_size)
{
    const bool big_dict = flags & 2;
    const bool literal_tree = flags & 4;
    std::size_t pos = 0;
    Tree lit;
    if (literal_tree)
        lit = read_tree(in, pos, 256);
    Tree len_tree = read_tree(in, pos, 64);
    Tree dist_tree = read_tree(in, pos, 64);

    BitReader br(in.subspan(pos));
    const unsigned dist_low_bits = big_dict ? 7 : 6;
    const unsigned min_match = literal_tree ? 3 : 2;
    std::vector<std::uint8_t> out;
    out.reserve(unpacked_size);
    while (out.size() < unpacked_size) {
        if (br.exhausted())
            throw DataError("implode: data ends early");
        if (br.get(1)) {
            out.push_back(static_cast<std::uint8_t>(literal_tree ? decode(br, lit) : br.get(8)));
            continue;
        }
        unsigned low = br.get(dist_low_bits);
        std::size_t dist = ((decode(br, dist_tree) << dist_low_bits) | low) + 1u;
        unsigned length = decode(br, len_tree);
        if (length == 63)
            length += br.get(8);
        length += min_match;
        for (unsigned i = 0; i < length && out.size() < unpacked_size; ++i) {
            std::uint8_t b = dist <= out.size() ? out[out.size() - dist] : 0;
            out.push_back(b);
        }
    }
    return out;
}

} // namespace bifi::data
