// Bi-Fi 2 source port – XP01 module 173C: panel resources (RESOURCE\PANELS.DAT) and the
// panel palette in a normal and a dimmed variant. Doc: docs/modules/panel.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 173C:0007 panels_load – PANELS.DAT {+0 panel image, +4 palette {start, count,
// rgb}, +8 item images} (offsets relocated); item images DS:169C[1..2F] via the table
// DS:0546; palette set (also dimmed via pal_load), then two ramp variants of it at start+80h:
// DS:1D42 normal-dark (ramps 3/2/2), DS:1D46 (ramps 1/1/1).
void Xp01::panels_load()
{
    const FarPtr fi{0x0910, core::kScratchSeg}; // bp-5Eh
    FarPtr p = res_load(fi, {0x0B92, ds.seg()});
    ds.set_ptr(0x2CEA, p);
    reloc_offset_list(p);
    for (std::uint16_t si = 0x2F; si != 0; --si) {
        FarPtr e = p + static_cast<std::uint16_t>(ds.u8(static_cast<std::uint16_t>(si + 0x546)) << 2);
        ds.set_ptr(static_cast<std::uint16_t>(0x169C + (si << 2)), ptr(e, 8));
    }
    ds.set_ptr(0x2D30, {0x169C, ds.seg()});
    vga_wait_vretrace();
    pal_load(ptr(p, 4));
    FarPtr pal = ptr(ds.ptr(0x2CEA), 4);
    ds.set16(0x1D4C, static_cast<std::uint16_t>(b(pal) + 0x80));
    const std::uint16_t n = b(pal, 1);
    ds.set16(0x1D4A, n);
    FarPtr a = mem_alloc_fill(static_cast<std::uint16_t>(n * 6));
    ds.set_ptr(0x1D42, a);
    ds.set_ptr(0x1D46, a + static_cast<std::uint16_t>(ds.u16(0x1D4A) * 3));
    pal = ptr(ds.ptr(0x2CEA), 4);
    pal_ramp_apply3(pal + 2, ds.ptr(0x1D42), 3, 2, 2, ds.u16(0x1D4A));
    pal = ptr(ds.ptr(0x2CEA), 4);
    pal_ramp_apply3(pal + 2, ds.ptr(0x1D46), 1, 1, 1, ds.u16(0x1D4A));
    pal_set(ds.ptr(0x1D42), ds.u16(0x1D4C), ds.u16(0x1D4A));
}

// orig: XP01 173C:012D panels_palette(v) – selects variant v (0/1) of the upper palette half
// if it is not already active (DS:0576).
void Xp01::panels_palette(std::uint16_t v)
{
    if (v == ds.u16(0x576))
        return;
    ds.set16(0x576, v);
    pal_set(ds.ptr(static_cast<std::uint16_t>(0x1D42 + (v << 2))), ds.u16(0x1D4C), ds.u16(0x1D4A));
}

} // namespace bifi::engine
