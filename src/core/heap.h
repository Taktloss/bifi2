// Bi-Fi 2 source port – the memory manager of XP01 (module 307D) and XP00 (1D4F), ported 1:1.
// All state lives where the original keeps it: variables in the module's code segment
// (CS:0000…0035), block headers in front of the data, arena bounds DS:007D/0081 in DGROUP,
// DOS blocks on the MCB chain (core::DosMcb). Doc: docs/modules/heap.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "core/dosmcb.h"
#include "core/dosmem.h"

namespace bifi::core {

// Where a program keeps the manager: Ghidra segments of its code and of DGROUP, DGROUP offsets
// of the PSP segment and the arena bounds (Turbo C _psp, _heapbase/_brklvl).
struct HeapLayout {
    std::uint16_t code;      // Ghidra segment of the module
    std::uint16_t dgroup;    // Ghidra segment of DGROUP
    std::uint16_t ds_psp, ds_arena, ds_arena_end;
};
inline constexpr HeapLayout kHeapXp01{0x307D, 0x350A, 0x006F, 0x007D, 0x0081};
// XP00 1D4F: byte-identical to XP01 307D up to the DGROUP offsets (+0Ch); XP01 0790
// mem_alloc_fill and 0870 mem_max_free are missing, 07D0/0840 sit at 0790/0800 (docs/modules/xp00.md).
inline constexpr HeapLayout kHeapXp00{0x1D4F, 0x1DD7, 0x007B, 0x0089, 0x008D};

class Heap {
public:
    explicit Heap(DosMemory& mem, const HeapLayout& layout = kHeapXp01) : mem_(mem), dos_(mem), lay_(layout) {}

    void init();                                    // orig: XP01 307D:0081 heap_init
    FarPtr alloc(std::uint16_t size);               // orig: XP01 307D:0750 mem_alloc
    FarPtr alloc_fill(std::uint16_t size);          // orig: XP01 307D:0790 mem_alloc_fill
    FarPtr alloc_huge_fill(std::uint32_t size);     // orig: XP01 307D:07D0 mem_alloc_huge_fill
    int free(FarPtr p);                             // orig: XP01 307D:0720 mem_free (0 = ok, 5 = bad)
    int free2(FarPtr p);                            // orig: XP01 307D:0840 mem_free2 (0 unless bad)
    std::uint32_t max_free();                       // orig: XP01 307D:0870 mem_max_free (bytes)

    DosMcb& dos() { return dos_; }

private:
    void setup();                                        // 307D:0036
    std::uint16_t check(FarPtr p, std::uint16_t cx);      // via CS:[0004] (0092)
    bool unlink(std::uint16_t es);                        // via CS:[0008] (00BE), true = CF
    FarPtr hook(std::uint16_t ax);                        // via CS:[0000] (0085)
    std::uint16_t release(std::uint16_t h);               // 307D:0110 (DS = header)
    std::uint16_t alloc_internal(std::uint16_t ax, std::uint16_t dx, std::uint16_t& es); // 0300

    std::uint16_t cs() const;
    std::uint16_t cw(std::uint16_t off) const;
    void set_cw(std::uint16_t off, std::uint16_t v);
    std::uint8_t mark(std::uint16_t h) const { return mem_.u8(h, 0x0A); }
    std::uint16_t prev_size(std::uint16_t h) const { return mem_.u16(h, 0x0C); }
    std::uint16_t size(std::uint16_t h) const { return mem_.u16(h, 0x0E); }

    DosMemory& mem_;
    DosMcb dos_;
    HeapLayout lay_;
};

} // namespace bifi::core
