// Bi-Fi 2 source port – XP00 (intro, main menu, jukebox). Own object with its own DOS image
// (CLAUDE.md, decision XP00); ported functions work on XP00's original addresses. Shared
// algorithms come from core/ and gfx/, glue code carries "orig: XP00" comments.
// Doc: docs/modules/xp00.md.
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
#include "engine/program.h"

namespace bifi::engine {

class Xp00 : public Program {
public:
    Xp00(core::DosMemory& mem, core::Dos* dos = nullptr);

    core::Segment ds; // DGROUP (Ghidra 1DD7)
    core::Heap heap;  // 1D4F (= XP01 307D, other DGROUP offsets; core/heap.h)
    // Address-free functions shared with XP01 (11E8, 1D47, 1D22, 1076:0907): engine/program.h.

    // ---- 1D4F: memory manager (core::Heap) ----
    FarPtr mem_alloc(std::uint16_t paras) { return heap.alloc(paras); }                 // 1D4F:0750
    FarPtr mem_alloc_huge_fill(std::uint32_t paras) { return heap.alloc_huge_fill(paras); } // 1D4F:0790
    std::int16_t mem_free(FarPtr p) { return static_cast<std::int16_t>(heap.free(p)); }  // 1D4F:0720
    std::int16_t mem_free2(FarPtr p) { return static_cast<std::int16_t>(heap.free2(p)); } // 1D4F:0800

    // ---- 1076: system start, files, allocation with abort (engine/xp00_m1076.cpp) ----
    [[noreturn]] void fatal_exit(std::uint16_t fmt_off, FarPtr arg = {});                  // 1076:080C
    FarPtr unpack_in_memory(FarPtr src, std::uint32_t srclen, FarPtr dst, std::uint32_t dstmax); // 1076:094D
    void file_load(FarPtr fileinfo);                                                        // 1076:0A71
    void fileinfo_alloc(FarPtr p, std::uint32_t size);                                      // 1076:0C0E
    void path_make(FarPtr name, FarPtr dst, std::uint16_t max);                             // 1076:0C74
    std::uint32_t file_load_into(FarPtr name, FarPtr buf, std::uint32_t max);              // 1076:0CE5
    void file_seek_or_die(FarPtr name, std::uint16_t handle, std::uint32_t pos);            // 1076:0FF8 (near)
    FarPtr xalloc(std::uint32_t size);                                                      // 1076:0ECF
    FarPtr res_load_from_group(FarPtr group, std::uint16_t i);                              // 1076:1029 (near)
    std::uint32_t memgroup_size(FarPtr table, std::uint16_t i);                             // 1076:1651

    // Differential tests: ported functions by Ghidra address, word arguments as pushed for the
    // original (cdecl, far pointers off, seg); result DX:AX.
    using ProbeFn = std::function<std::uint32_t(const std::vector<std::uint16_t>&)>;
    const std::map<std::string, ProbeFn>& probe_functions();

private:
    std::map<std::string, ProbeFn> probes_;
};

} // namespace bifi::engine
