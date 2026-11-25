// Bi-Fi 2 source port – DOS memory blocks (INT 21h 48h/49h/4Ah) on the MCB chain in the
// emulated memory. Not original code: replaces DOS. Semantics of DOSBox-X (the reference machine
// of all observations, src/dos/dos_memory.cpp): first fit, free neighbours are joined, a failed
// resize sets the block to the maximum. Doc: docs/modules/heap.md ("DOS-Speicher").
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "core/dosmem.h"

namespace bifi::core {

class DosMcb {
public:
    // Start of the chain the port models (environment block of XP01; the blocks below it are
    // all in use in DOSBox-X and never change).
    static constexpr std::uint16_t kFirstMcb = 0x07C9;
    static constexpr std::uint16_t kTopSeg = 0x9FFF; // end of conventional memory (PSP:0002)

    explicit DosMcb(DosMemory& mem) : mem_(mem) {}

    // Chain as after the Turbo C start-up in DOSBox-X: environment 07C9 (49h), program 0813
    // (`program_paras`), both named after the program ("XP01", "XP00"), the rest free up to kTopSeg.
    void reset(std::uint16_t program_paras, const char* name = "XP01");

    // Results: 0 = ok, otherwise the DOS error code (CF set). `blocks` as BX afterwards.
    std::uint16_t alloc(std::uint16_t& seg, std::uint16_t& blocks);  // 48h
    std::uint16_t free(std::uint16_t seg);                            // 49h
    std::uint16_t resize(std::uint16_t seg, std::uint16_t& blocks);  // 4Ah

private:
    char type(std::uint16_t m) const { return static_cast<char>(mem_.u8(m, 0)); }
    std::uint16_t owner(std::uint16_t m) const { return mem_.u16(m, 1); }
    std::uint16_t size(std::uint16_t m) const { return mem_.u16(m, 3); }
    void set_type(std::uint16_t m, char t) { mem_.set8(m, 0, static_cast<std::uint8_t>(t)); }
    void set_owner(std::uint16_t m, std::uint16_t v) { mem_.set16(m, 1, v); }
    void set_size(std::uint16_t m, std::uint16_t v) { mem_.set16(m, 3, v); }
    bool valid(std::uint16_t m) const { return type(m) == 'M' || type(m) == 'Z'; }
    bool last(std::uint16_t m) const { return type(m) == 'Z'; }
    void set_name_from_psp(std::uint16_t m);
    void compress(std::uint16_t first_segment = 0);

    DosMemory& mem_;
};

} // namespace bifi::core
