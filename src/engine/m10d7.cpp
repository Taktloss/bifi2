// Bi-Fi 2 source port – XP01 module 10D7 (assembler): pointer relocation and huge copies.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {

// Common tail of the relocation routines: base (DS:SI) + 32-bit offset (CX:BX) -> normalised
// far pointer. "and bx, 0FFF0h; or bx, cx; ror bx, 4" – exact for offsets below 1 MiB.
FarPtr add_normalized(FarPtr base, std::uint32_t off)
{
    std::uint32_t sum = static_cast<std::uint32_t>(base.off) + (off & 0xFFFF);
    auto bx = static_cast<std::uint16_t>(sum);
    auto cx = static_cast<std::uint16_t>((off >> 16) + (sum >> 16));
    std::uint16_t ax = bx & 0xF;
    bx = static_cast<std::uint16_t>((bx & 0xFFF0) | cx);
    bx = static_cast<std::uint16_t>((bx >> 4) | (bx << 12)); // ror bx, 4
    return {ax, static_cast<std::uint16_t>(base.seg + bx)};
}

} // namespace

// orig: XP01 10D7:0147 / XP00 11E8:0143 reloc_offset_list – 0-terminated uint32 offsets relative to the table
// itself become far pointers; returns their number.
std::uint16_t Program::reloc_offset_list(FarPtr table)
{
    std::uint16_t n = 0;
    FarPtr di = table;
    for (;;) {
        std::uint32_t off = d(di);
        if (off == 0)
            return n;
        setptr(di, 0, add_normalized(table, off));
        di = di + 4;
        ++n;
    }
}

// orig: XP01 10D7:018C reloc_offsets
void Program::reloc_offsets(FarPtr base, FarPtr table, std::uint16_t n)
{
    FarPtr di = table;
    for (; n; --n, di = di + 4)
        setptr(di, 0, add_normalized(base, d(di)));
}

// orig: XP01 10D7:01C9 / XP00 11E8:01C5 reloc_offsets_nz – like reloc_offsets, a 0 offset stays a NULL pointer.
void Program::reloc_offsets_nz(FarPtr base, FarPtr table, std::uint16_t n)
{
    FarPtr di = table;
    for (; n; --n, di = di + 4) {
        std::uint32_t off = d(di);
        setptr(di, 0, off ? add_normalized(base, off) : FarPtr{});
    }
}

// orig: XP01 10D7:020D ptr_normalize
FarPtr Program::ptr_normalize(FarPtr p)
{
    return {static_cast<std::uint16_t>(p.off & 0xF), static_cast<std::uint16_t>(p.seg + (p.off >> 4))};
}

// orig: XP01 10D7:0220 / XP00 11E8:021C ptr_add
FarPtr Program::ptr_add(FarPtr p, std::uint32_t off)
{
    return add_normalized(p, off);
}

// orig: XP01 10D7:0243 / XP00 11E8:023F mem_copy_huge – both pointers normalised; 32 KiB chunks (bit 31 of n
// is dropped by "shl bx,1; rcl cx,1; shr bx,1").
void Program::mem_copy_huge(FarPtr src, FarPtr dst, std::uint32_t n)
{
    FarPtr s = ptr_normalize(src), t = ptr_normalize(dst);
    std::uint16_t lo = static_cast<std::uint16_t>(n);
    std::uint16_t hi = static_cast<std::uint16_t>(n >> 16);
    hi = static_cast<std::uint16_t>((hi << 1) | (lo >> 15)); // number of 32-KiB chunks
    lo &= 0x7FFF;
    // rep movsw: whole words are read before they are written (matters for overlap).
    auto words = [&](FarPtr a, FarPtr z, unsigned count) {
        for (unsigned i = 0; i < count; ++i) {
            std::uint8_t lo8 = mem.b(a.linear() + 2 * i), hi8 = mem.b(a.linear() + 2 * i + 1);
            mem.b(z.linear() + 2 * i) = lo8;
            mem.b(z.linear() + 2 * i + 1) = hi8;
        }
    };
    for (; hi; --hi) {
        words(s, t, 0x4000);
        s = {static_cast<std::uint16_t>(s.off & 0xF), static_cast<std::uint16_t>(s.seg + 0x800)};
        t = {static_cast<std::uint16_t>(t.off & 0xF), static_cast<std::uint16_t>(t.seg + 0x800)};
    }
    words(s, t, lo >> 1);
    if (lo & 1)
        mem.b(t.linear() + lo - 1) = mem.b(s.linear() + lo - 1);
}

// orig: XP01 10D7:0008 / XP00 11E8:0004 vga_set_palette(rgb, start, count) – port 3C8h = start, then 3·count
// bytes to 3C9h (the DAC keeps 6 bits and wraps after entry 255).
void Program::vga_set_palette(FarPtr rgb, std::uint16_t start, std::uint16_t count)
{
    std::uint16_t cx = static_cast<std::uint16_t>(count * 3);
    unsigned idx = (start & 0xFF) * 3u;
    for (std::uint16_t i = 0; i < cx; ++i) {
        dac[idx] = b(rgb, i) & 0x3F;
        idx = (idx + 1) % 768;
    }
}

// orig: XP01 10D7:002B / XP00 11E8:0027 pal_scale(src, dst, count, factor) – v·f/256 rounded over bit 7,
// at most 63; a product above 0xFFFF gives 63; f = 0 clears. A count of 0 runs the
// "dec cx / jne" loop 65536 times as in the original.
void Program::pal_scale(FarPtr src, FarPtr dst, std::uint16_t count, std::uint16_t factor)
{
    std::uint16_t cx = static_cast<std::uint16_t>(count * 3);
    if (factor == 0) {
        for (std::uint16_t i = 0; i < cx; ++i)
            setb(dst, i, 0);
        return;
    }
    std::uint16_t i = 0;
    do {
        std::uint32_t prod = static_cast<std::uint32_t>(b(src, i)) * factor;
        std::uint32_t v = prod > 0xFFFF ? 0x3F : (prod >> 8) + ((prod >> 7) & 1);
        setb(dst, i, static_cast<std::uint8_t>(v < 0x3F ? v : 0x3F));
        ++i;
    } while (--cx);
}

} // namespace bifi::engine
