// Bi-Fi 2 source port – what XP00 and XP01 share without any data address: memory access on
// far pointers, the VGA DAC, and functions that are byte-identical in both programs (no
// DGROUP or code-segment variables; tools/re/constdiff.py: no constant differs). Each function
// names both originals ("orig: XP01 … / XP00 …"). Doc: docs/modules/xp00.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>

#include "core/dos.h"
#include "core/dosmem.h"
#include "engine/dosfiles.h"

namespace bifi::engine {

using core::FarPtr;

// fatal_exit of either program: the port stops with this exception (message = format string).
struct FatalExit : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Program {
public:
    Program(core::DosMemory& m, core::Dos* d, const DosFilesLayout& files_layout)
        : mem(m), dos(d), files(m, d, files_layout) {}

    core::DosMemory& mem;
    core::Dos* dos;       // file services (nullptr in pure memory tests)
    DosFiles files;       // XP01 2FF3/3017, XP00 1CEC/1D03 (engine/dosfiles.h)
    std::array<std::uint8_t, 768> dac{}; // VGA DAC (6-bit RGB), written through ports 3C8h/3C9h

    // ---- memory helpers on far pointers ----
    std::uint8_t b(FarPtr p, int o = 0) const { return mem.u8(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint16_t w(FarPtr p, int o = 0) const { return mem.u16(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint32_t d(FarPtr p, int o = 0) const { return mem.u32(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    FarPtr ptr(FarPtr p, int o = 0) const { return mem.ptr(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    void setb(FarPtr p, int o, std::uint8_t v) { mem.set8(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setw(FarPtr p, int o, std::uint16_t v) { mem.set16(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setd(FarPtr p, int o, std::uint32_t v) { mem.set32(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setptr(FarPtr p, int o, FarPtr v) { mem.set_ptr(p.seg, static_cast<std::uint16_t>(p.off + o), v); }

    //                                                                       XP01        XP00
    // ---- pointers, block copies, palette (XP01 10D7 / XP00 11E8) ----
    std::uint16_t reloc_offset_list(FarPtr table);                       // 10D7:0147  11E8:0143
    void reloc_offsets(FarPtr base, FarPtr table, std::uint16_t n);       // 10D7:018C  –
    void reloc_offsets_nz(FarPtr base, FarPtr table, std::uint16_t n);    // 10D7:01C9  11E8:01C5
    static FarPtr ptr_normalize(FarPtr p);                                // 10D7:020D  –
    static FarPtr ptr_add(FarPtr p, std::uint32_t off);                   // 10D7:0220  11E8:021C
    void mem_copy_huge(FarPtr src, FarPtr dst, std::uint32_t n);          // 10D7:0243  11E8:023F
    void vga_set_palette(FarPtr rgb, std::uint16_t start, std::uint16_t count);        // 10D7:0008  11E8:0004
    void pal_scale(FarPtr src, FarPtr dst, std::uint16_t count, std::uint16_t factor); // 10D7:002B  11E8:0027

    // ---- memory block routines (XP01 306F / XP00 1D47) ----
    void mem_set(FarPtr dst, std::uint8_t v, std::uint16_t n);            // 306F:0000  1D47:000A
    void mem_copy(FarPtr src, FarPtr dst, std::uint16_t n);               // 306F:001E  1D47:0028
    std::int16_t mem_cmp_len(FarPtr a, FarPtr b, std::int16_t n);         // 306F:0042  1D47:004C

    // ---- strings (XP01 3044 / XP00 1D22) ----
    std::uint16_t wstrlen(FarPtr s);                                      // 3044:000C  1D22:000A
    FarPtr str_rfind(FarPtr s, std::uint8_t c);                           // 3044:0032  1D22:0030
    FarPtr str_find(FarPtr s, std::uint8_t c);                            // 3044:0062  –
    void str_copy_n(FarPtr src, FarPtr dst, std::uint16_t n);             // 3044:00BA  1D22:008A
    void str_copy(FarPtr src, FarPtr dst);                                // 3044:00E8  1D22:00B8
    std::int16_t str_cmp(FarPtr a, FarPtr b);                             // 3044:010E  1D22:00DE
    FarPtr str_cat(FarPtr dst, FarPtr src);                               // 3044:014C  –
    std::uint16_t str_len(FarPtr s);                                      // 3044:0296  1D22:0240

    // ---- DOS file wrappers (DosFiles) ----
    std::int16_t dos_open(FarPtr name, std::uint8_t mode) { return files.open(name, mode); }
    std::int16_t dos_create(FarPtr name, std::uint8_t attr) { return files.create(name, attr); }
    std::int16_t dos_close(std::uint16_t h) { return files.close(h); }
    std::int16_t dos_read(std::uint16_t h, FarPtr buf, std::uint16_t n) { return files.read(h, buf, n); }
    std::int16_t dos_write(std::uint16_t h, FarPtr buf, std::uint16_t n) { return files.write(h, buf, n); }
    std::int16_t dos_write_line(std::uint16_t h, FarPtr s) { return files.write_line(h, s); } // XP01 only
    void dos_close_all() { files.close_all(); }
    std::int32_t dos_seek(std::uint16_t h, std::int32_t pos) { return files.seek(h, pos); }
    std::int32_t dos_file_size(FarPtr name) { return files.file_size(name); }
    // huge file I/O (XP01 10D7 / XP00 11E8; only the far call to dos_read/dos_write differs)
    std::int16_t file_read_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n);  // 10D7:0073  11E8:006F
    std::int16_t file_write_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n); // 10D7:00DD  11E8:00D9

    // ---- RIB unpacker (assembler, XP01 2E84 / XP00 1A97, 287 bytes identical) ----
    void rib_unpack(FarPtr buf, std::uint32_t packed, std::uint32_t unpacked); // 2E84:0000  1A97:0000

    // ---- pointer list (XP01 1104 / XP00 1076) ----
    std::uint16_t ptrlist_append(FarPtr list, std::uint32_t value);       // 1104:097A  1076:0907
};

} // namespace bifi::engine
