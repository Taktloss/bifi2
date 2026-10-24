// Bi-Fi 2 source port – XP01 (game engine). Ported functions operate on the emulated DOS
// memory through the original addresses (docs/ARCHITECTURE.md §4). Each function carries an
// "orig:" comment with its Ghidra address; module = source file engine/mSSSS.cpp.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/dos.h"
#include "core/dosmem.h"
#include "core/heap.h"

namespace bifi::engine {

using core::FarPtr;

class Xp01 {
public:
    Xp01(core::DosMemory& mem, core::Dos* dos = nullptr);

    core::DosMemory& mem;
    core::Dos* dos; // file services (nullptr in pure memory tests)
    core::Segment ds; // DGROUP (Ghidra 350A)
    core::Heap heap;  // 307D interface (see core/heap.h)

    // ---- memory helpers on far pointers ----
    std::uint8_t b(FarPtr p, int o = 0) const { return mem.u8(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint16_t w(FarPtr p, int o = 0) const { return mem.u16(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint32_t d(FarPtr p, int o = 0) const { return mem.u32(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    FarPtr ptr(FarPtr p, int o = 0) const { return mem.ptr(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    void setb(FarPtr p, int o, std::uint8_t v) { mem.set8(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setw(FarPtr p, int o, std::uint16_t v) { mem.set16(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setd(FarPtr p, int o, std::uint32_t v) { mem.set32(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setptr(FarPtr p, int o, FarPtr v) { mem.set_ptr(p.seg, static_cast<std::uint16_t>(p.off + o), v); }

    // ---- 10D7: pointers and block copies ----
    std::uint16_t reloc_offset_list(FarPtr table);                       // 10D7:0147
    void reloc_offsets(FarPtr base, FarPtr table, std::uint16_t n);       // 10D7:018C
    void reloc_offsets_nz(FarPtr base, FarPtr table, std::uint16_t n);    // 10D7:01C9
    static FarPtr ptr_normalize(FarPtr p);                                // 10D7:020D
    static FarPtr ptr_add(FarPtr p, std::uint32_t off);                   // 10D7:0220
    void mem_copy_huge(FarPtr src, FarPtr dst, std::uint32_t n);          // 10D7:0243

    // ---- 306F: memory block routines ----
    void mem_set(FarPtr dst, std::uint8_t v, std::uint16_t n);           // 306F:0000
    void mem_copy(FarPtr src, FarPtr dst, std::uint16_t n);              // 306F:001E
    std::int16_t mem_cmp_len(FarPtr a, FarPtr b, std::int16_t n);         // 306F:0042

    // ---- 2FF3 / 3017: DOS file wrappers (assembler) ----
    std::int16_t dos_open(FarPtr name, std::uint8_t mode);                // 2FF3:0005
    std::int16_t dos_create(FarPtr name, std::uint8_t attr);              // 2FF3:003A
    std::int16_t dos_close(std::uint16_t handle);                         // 2FF3:0071
    std::int16_t dos_read(std::uint16_t handle, FarPtr buf, std::uint16_t n);   // 2FF3:009F
    std::int16_t dos_write(std::uint16_t handle, FarPtr buf, std::uint16_t n);  // 2FF3:00BE
    void dos_close_all();                                                 // 2FF3:00E1
    std::int32_t dos_seek(std::uint16_t handle, std::int32_t pos);        // 2FF3:01AA
    std::int32_t dos_file_size(FarPtr name);                              // 3017:0015

    // ---- 307D: memory manager (interface only, core::Heap) ----
    FarPtr mem_alloc(std::uint16_t size) { return heap.alloc(size); }                 // 307D:0750
    FarPtr mem_alloc_fill(std::uint16_t size) { return heap.alloc_fill(size); }       // 307D:0790
    FarPtr mem_alloc_huge_fill(std::uint32_t size) { return heap.alloc_huge_fill(size); } // 307D:07D0
    int mem_free(FarPtr p) { return heap.free(p); }                                   // 307D:0720
    std::uint32_t mem_max_free() const { return heap.max_free(); }                    // 307D:0870

    // ---- differential tests: call a ported function by name with word arguments ----
    using ProbeFn = std::function<std::uint32_t(const std::vector<std::uint16_t>&)>;
    const std::map<std::string, ProbeFn>& probe_functions();

private:
    std::map<std::string, ProbeFn> probes_;
};

} // namespace bifi::engine
