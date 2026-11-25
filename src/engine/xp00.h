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

    core::Dos* dos;   // file services (nullptr in pure memory tests)
    core::Segment ds; // DGROUP (Ghidra 1DD7)
    core::Heap heap;  // 1D4F (= XP01 307D, other DGROUP offsets; core/heap.h)
    // Address-free functions shared with XP01 (11E8, 1D47, 1D22, 1076:0907): engine/program.h.

    // ---- 1D4F: memory manager (core::Heap) ----
    FarPtr mem_alloc(std::uint16_t paras) { return heap.alloc(paras); }                 // 1D4F:0750
    FarPtr mem_alloc_huge_fill(std::uint32_t paras) { return heap.alloc_huge_fill(paras); } // 1D4F:0790
    std::int16_t mem_free(FarPtr p) { return static_cast<std::int16_t>(heap.free(p)); }  // 1D4F:0720
    std::int16_t mem_free2(FarPtr p) { return static_cast<std::int16_t>(heap.free2(p)); } // 1D4F:0800

    // Differential tests: ported functions by Ghidra address, word arguments as pushed for the
    // original (cdecl, far pointers off, seg); result DX:AX.
    using ProbeFn = std::function<std::uint32_t(const std::vector<std::uint16_t>&)>;
    const std::map<std::string, ProbeFn>& probe_functions();

private:
    std::map<std::string, ProbeFn> probes_;
};

} // namespace bifi::engine
