// Bi-Fi 2 source port – heap in the emulated DOS memory (interface of XP01 307D).
// UNVERIFIED: this is NOT a port of the original allocator (307D:0110/0300 with its DOS
// memory-block handling and block marks 55h/5Ah/8Ah/A8h). Blocks are paragraph aligned
// (seg:0000) with one header paragraph in front, like the original; the addresses chosen
// can differ from the original's. Port of 307D is open (docs/PROGRESS.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <map>

#include "core/dosmem.h"

namespace bifi::core {

class Heap {
public:
    // Heap from `first_seg` up to (excluding) `end_seg` (default: start of video memory).
    Heap(DosMemory& mem, std::uint16_t first_seg, std::uint16_t end_seg = kScratchSeg);

    FarPtr alloc(std::uint16_t size);               // orig: XP01 307D:0750 mem_alloc
    FarPtr alloc_fill(std::uint16_t size);          // orig: XP01 307D:0790 mem_alloc_fill
    FarPtr alloc_huge_fill(std::uint32_t size);     // orig: XP01 307D:07D0 mem_alloc_huge_fill
    int free(FarPtr p);                             // orig: XP01 307D:0720 mem_free (0 = ok)
    std::uint32_t max_free() const;                 // orig: XP01 307D:0870 mem_max_free

    static constexpr std::uint8_t kFill = 0; // orig: 307D CS:0034

private:
    FarPtr alloc_paras(std::uint32_t paras);
    DosMemory& mem_;
    std::uint16_t first_, end_;
    std::map<std::uint16_t, std::uint32_t> used_; // data segment -> paragraphs (incl. header)
};

} // namespace bifi::core
