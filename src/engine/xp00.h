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

    // Address-free functions shared with XP01 (11E8, 1D47, 1D22, 1076:0907): engine/program.h.

    // ---- 1D4F: memory manager (core::Heap) ----
    FarPtr mem_alloc(std::uint16_t paras) { return heap.alloc(paras); }                 // 1D4F:0750
    FarPtr mem_alloc_huge_fill(std::uint32_t paras) { return heap.alloc_huge_fill(paras); } // 1D4F:0790

    // ---- 1076: system start, files, allocation with abort (engine/xp00_m1076.cpp) ----
    [[noreturn]] void fatal_exit(std::uint16_t fmt_off, FarPtr arg = {}) override;         // 1076:080C
    FarPtr unpack_in_memory(FarPtr src, std::uint32_t srclen, FarPtr dst, std::uint32_t dstmax); // 1076:094D
    void file_load(FarPtr fileinfo);                                                        // 1076:0A71
    void fileinfo_alloc(FarPtr p, std::uint32_t size);                                      // 1076:0C0E
    void path_make(FarPtr name, FarPtr dst, std::uint16_t max) override;                    // 1076:0C74
    std::uint32_t file_load_into(FarPtr name, FarPtr buf, std::uint32_t max);              // 1076:0CE5
    void file_seek_or_die(FarPtr name, std::uint16_t handle, std::uint32_t pos);            // 1076:0FF8 (near)
    FarPtr xalloc(std::uint32_t size) override;                                             // 1076:0ECF
    FarPtr res_load_from_group(FarPtr group, std::uint16_t i);                              // 1076:1029 (near)
    FarPtr fgroup_open(FarPtr name, FarPtr fg);                                             // 1076:1136
    FarPtr fgroup_load(FarPtr fg, std::uint16_t idx, FarPtr buf, std::uint32_t max);       // 1076:1496
    std::uint32_t memgroup_size(FarPtr table, std::uint16_t i);                             // 1076:1651
    void version_check();                                                                   // 1076:107E (near)
    void pal_set(FarPtr rgb, std::uint16_t start, std::uint16_t count) override;            // 1076:088F
    void pal_load(FarPtr p) override;                                                       // 1076:08CC
    std::uint16_t cursor_style(std::uint16_t n);                                            // 1076:05FE
    void sys_start();                                                                       // 1076:0002
    void load_cfg();                                                                        // 105C:00E4 (near)
    std::uint16_t xp00_main();                                                              // 105C:0008 (result: errorlevel)
    void snd_play_music(FarPtr song, std::int16_t mode);                                    // 1076:065A
    void snd_fade_music(std::int16_t speed);                                                // 1076:0756
    void snd_stop_music();                                                                  // 1076:07A7
    void snd_play_sfx(FarPtr sfx, std::uint16_t a2, std::uint16_t arg);                     // 1076:07C9 (a2 unused)
    void snd_stop_sfx();                                                                    // 1076:07F5

    // ---- 1248:09CD, 1311: intro, main menu, jukebox (engine/xp00_m1311.cpp) ----
    void input_restart();                                                                   // 1248:09CD
    std::uint16_t intro_poll_abort();                                                       // 1311:0002
    void intro_fade_step(FarPtr src, FarPtr dst, std::uint16_t n, std::uint16_t level);     // 1311:001E
    void intro_fade(FarPtr src, std::uint16_t n, std::int16_t step, std::int16_t from, std::int16_t to); // 1311:0056
    void intro_fade_dir(FarPtr pal, std::uint16_t n, std::int16_t step);                    // 1311:00DD
    void intro_wait(std::uint16_t ticks);                                                   // 1311:010B
    void intro_play_frames(FarPtr tab);                                                     // 1311:0134
    void intro_show_still(FarPtr img, FarPtr pal, std::uint16_t wait, std::int16_t step);   // 1311:0243
    void intro_show_entry(FarPtr fg, std::uint16_t i, std::uint16_t wait, std::int16_t step); // 1311:02C1
    std::uint16_t main_menu();                                                              // 1311:0342
    std::uint16_t intro_sequence();                                                         // 1311:059D
    void jukebox();                                                                         // 1311:0789
    void jukebox_run();                                                                     // 1311:0BB5

    // Differential tests: ported functions by Ghidra address, word arguments as pushed for the
    // original (cdecl, far pointers off, seg); result DX:AX.
    const std::map<std::string, ProbeFn>& probe_functions();

private:
    std::map<std::string, ProbeFn> probes_;
};

} // namespace bifi::engine
