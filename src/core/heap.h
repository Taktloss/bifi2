// Bi-Fi 2 source port – heap in the emulated DOS memory (interface of XP01 307D).
// Not a port of the original allocator (307D:0110/0300): its block addresses depend on the
// DOS memory state of each machine (drivers, environment), so they are not reproducible even
// for the original. This allocator is deterministic and keeps ALL its state in the emulated
// memory (block list below; head in the scratch segment), so memory snapshots carry it – the
// differential tests install the same allocator in the emulated original
// (tests/re/xp01diff.py). Blocks are paragraph aligned (seg:0000) with one header paragraph
// in front, like the original's.
//
// Layout: scratch 9F00:0000 head (first header seg, 0 = none), :0002 heap start seg,
// :0004 heap end seg. Header paragraph H: +0 "HP", +2 paragraphs incl. header, +4 next header
// seg (0 = last), +6 used (1) / free (0). Data at (H+1):0000.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "core/dosmem.h"

namespace bifi::core {

// First header paragraph as in the original (DOSBox-X, docs/modules/sysinit.md): the program
// block ends at 3333h, then the 400h-byte table of 2FB8:0270 (MCB 3333h) and the game heap
// (MCB 3374h) – its first allocation (back buffer) is 3376:0000.
constexpr std::uint16_t kHeapStartSeg = 0x3375;

class Heap {
public:
    explicit Heap(DosMemory& mem) : mem_(mem) {}
    // Empty heap from `first_seg` up to (excluding) `end_seg`.
    void init(std::uint16_t first_seg = kHeapStartSeg, std::uint16_t end_seg = kScratchSeg);

    FarPtr alloc(std::uint16_t size);               // orig: XP01 307D:0750 mem_alloc
    FarPtr alloc_fill(std::uint16_t size);          // orig: XP01 307D:0790 mem_alloc_fill
    FarPtr alloc_huge_fill(std::uint32_t size);     // orig: XP01 307D:07D0 mem_alloc_huge_fill
    int free(FarPtr p);                             // orig: XP01 307D:0720 mem_free (0 = ok, 5 = bad)
    std::uint32_t max_free() const;                 // orig: XP01 307D:0870 mem_max_free (bytes)

    static constexpr std::uint8_t kFill = 0; // orig: 307D CS:0034

private:
    FarPtr alloc_paras(std::uint32_t paras);
    DosMemory& mem_;
};

} // namespace bifi::core
