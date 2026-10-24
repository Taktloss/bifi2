// Bi-Fi 2 source port – heap in the emulated DOS memory (first fit, see heap.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/heap.h"

#include <algorithm>

namespace bifi::core {

Heap::Heap(DosMemory& mem, std::uint16_t first_seg, std::uint16_t end_seg)
    : mem_(mem), first_(first_seg), end_(end_seg)
{
}

FarPtr Heap::alloc_paras(std::uint32_t paras)
{
    // First fit over the gaps between used blocks (each block = header paragraph + data).
    std::uint32_t need = paras + 1;
    std::uint32_t pos = first_;
    for (const auto& [seg, len] : used_) {
        std::uint32_t hdr = seg - 1u;
        if (hdr >= pos && hdr - pos >= need)
            break;
        pos = std::max<std::uint32_t>(pos, hdr + len);
    }
    if (pos + need > end_)
        return {};
    auto data_seg = static_cast<std::uint16_t>(pos + 1);
    used_[data_seg] = need;
    // Header paragraph: size in paragraphs at +0E, mark at +0A (UNVERIFIED layout details).
    mem_.set16(static_cast<std::uint16_t>(pos), 0x0E, static_cast<std::uint16_t>(need));
    mem_.set8(static_cast<std::uint16_t>(pos), 0x0A, 0x5A);
    return {0, data_seg};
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
        return 5; // invalid pointer (orig: error 5 from the block check 307D:0092)
    return used_.erase(p.seg) ? 0 : 5;
}

std::uint32_t Heap::max_free() const
{
    std::uint32_t best = 0, pos = first_;
    for (const auto& [seg, len] : used_) {
        std::uint32_t hdr = seg - 1u;
        if (hdr > pos)
            best = std::max(best, hdr - pos);
        pos = std::max<std::uint32_t>(pos, hdr + len);
    }
    if (end_ > pos)
        best = std::max<std::uint32_t>(best, end_ - pos);
    return best * 16;
}

} // namespace bifi::core
