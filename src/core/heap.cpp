// Bi-Fi 2 source port – deterministic heap in the emulated DOS memory (see heap.h).
// The same algorithm is implemented in tests/re/xp01diff.py (keep both in sync).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/heap.h"

#include <algorithm>

namespace bifi::core {

namespace {
constexpr std::uint16_t kMagic = 0x5048; // "HP"
struct Hdr {
    DosMemory& m;
    std::uint16_t s;
    std::uint16_t paras() const { return m.u16(s, 2); }
    std::uint16_t next() const { return m.u16(s, 4); }
    bool used() const { return m.u16(s, 6) != 0; }
    void set(std::uint16_t paras, std::uint16_t next, bool used)
    {
        m.set16(s, 0, kMagic);
        m.set16(s, 2, paras);
        m.set16(s, 4, next);
        m.set16(s, 6, used ? 1 : 0);
    }
};
} // namespace

void Heap::init(std::uint16_t first_seg, std::uint16_t end_seg)
{
    mem_.set16(kScratchSeg, 0, 0);
    mem_.set16(kScratchSeg, 2, first_seg);
    mem_.set16(kScratchSeg, 4, end_seg);
}

FarPtr Heap::alloc_paras(std::uint32_t paras)
{
    const std::uint32_t need = paras + 1;
    if (need > 0xFFFF)
        return {};
    std::uint16_t prev = 0;
    for (std::uint16_t h = mem_.u16(kScratchSeg, 0); h; prev = h, h = Hdr{mem_, h}.next()) {
        Hdr b{mem_, h};
        if (b.used() || b.paras() < need)
            continue;
        if (b.paras() > need) { // split: the rest becomes a free block
            auto rest = static_cast<std::uint16_t>(h + need);
            Hdr{mem_, rest}.set(static_cast<std::uint16_t>(b.paras() - need), b.next(), false);
            b.set(static_cast<std::uint16_t>(need), rest, true);
        } else {
            b.set(b.paras(), b.next(), true);
        }
        return {0, static_cast<std::uint16_t>(h + 1)};
    }
    // Append after the last block.
    std::uint32_t pos = prev ? prev + static_cast<std::uint32_t>(Hdr{mem_, prev}.paras()) : mem_.u16(kScratchSeg, 2);
    if (pos + need > mem_.u16(kScratchSeg, 4))
        return {};
    auto h = static_cast<std::uint16_t>(pos);
    Hdr{mem_, h}.set(static_cast<std::uint16_t>(need), 0, true);
    if (prev)
        mem_.set16(prev, 4, h);
    else
        mem_.set16(kScratchSeg, 0, h);
    return {0, static_cast<std::uint16_t>(h + 1)};
}

FarPtr Heap::alloc(std::uint16_t size)
{
    return alloc_paras((static_cast<std::uint32_t>(size) + 15) / 16);
}

FarPtr Heap::alloc_fill(std::uint16_t size)
{
    FarPtr p = alloc(size);
    if (!p.null())
        std::fill_n(mem_.span(p, size).begin(), size, kFill);
    return p;
}

FarPtr Heap::alloc_huge_fill(std::uint32_t size)
{
    FarPtr p = alloc_paras((size + 15) / 16);
    if (!p.null())
        std::fill_n(mem_.span(p, size).begin(), size, kFill);
    return p;
}

int Heap::free(FarPtr p)
{
    if (p.off != 0)
        return 5;
    auto target = static_cast<std::uint16_t>(p.seg - 1);
    std::uint16_t prev = 0;
    for (std::uint16_t h = mem_.u16(kScratchSeg, 0); h; prev = h, h = Hdr{mem_, h}.next()) {
        if (h != target)
            continue;
        Hdr b{mem_, h};
        if (!b.used())
            return 5;
        b.set(b.paras(), b.next(), false);
        // Merge with a free successor, then with a free predecessor.
        if (std::uint16_t n = b.next(); n && !Hdr{mem_, n}.used())
            b.set(static_cast<std::uint16_t>(b.paras() + Hdr{mem_, n}.paras()), Hdr{mem_, n}.next(), false);
        if (prev && !Hdr{mem_, prev}.used()) {
            Hdr a{mem_, prev};
            a.set(static_cast<std::uint16_t>(a.paras() + b.paras()), b.next(), false);
        }
        return 0;
    }
    return 5;
}

std::uint32_t Heap::max_free() const
{
    std::uint32_t best = 0;
    std::uint16_t last = 0;
    for (std::uint16_t h = mem_.u16(kScratchSeg, 0); h; last = h, h = mem_.u16(h, 4))
        if (!mem_.u16(h, 6))
            best = std::max<std::uint32_t>(best, mem_.u16(h, 2) - 1u);
    std::uint32_t pos = last ? last + static_cast<std::uint32_t>(mem_.u16(last, 2)) : mem_.u16(kScratchSeg, 2);
    std::uint32_t end = mem_.u16(kScratchSeg, 4);
    if (end > pos + 1)
        best = std::max(best, end - pos - 1);
    return best * 16;
}

} // namespace bifi::core
