// Bi-Fi 2 source port – XP01 module 12AF (assembler): brightness ramps. The four 64-byte
// ramps live in the code segment (CS:00A0), as in the original.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kRamps = 0x00A0;
}

// orig: XP01 12AF:01A0 pal_ramp_build(ramp, start, n) – invalid arguments are ignored. The
// value starts at `start` and grows by one whenever a countdown (reloaded with i / n)
// expires; capped at 0x3F.
void Xp01::pal_ramp_build(std::uint16_t ramp, std::uint16_t start, std::uint16_t n)
{
    if (ramp > 3 || start > 0x3F || n == 0 || n > 0x40)
        return;
    FarPtr di{static_cast<std::uint16_t>(kRamps + (ramp << 6)), core::ghidra_seg(0x12AF)};
    std::uint8_t al = static_cast<std::uint8_t>(start), bh = al;
    std::int8_t ah = 0; // cdq: start <= 0x3F, so AH = 0 and DX = 0
    std::uint16_t dx = 0;
    for (int i = 0; i < 64; ++i) {
        setb(di, i, al);
        if (--ah < 0) {
            ++bh;
            ah = static_cast<std::int8_t>(dx / n); // div bl (dx < 64)
            al = bh < 0x3F ? bh : 0x3F;
        }
        ++dx;
    }
}

// orig: XP01 12AF:01EF pal_ramp_apply(src, dst, count) – 3·count bytes through "xlat cs:"
// at CS:00A0 with the full byte as index (values above 63 reach the next ramps).
void Xp01::pal_ramp_apply(FarPtr src, FarPtr dst, std::uint16_t count)
{
    if (static_cast<std::uint16_t>(count << 1) == 0)
        return;
    std::uint16_t cx = static_cast<std::uint16_t>(count * 3);
    FarPtr t{kRamps, core::ghidra_seg(0x12AF)};
    std::uint16_t i = 0;
    do {
        setb(dst, i, b(t, b(src, i)));
        ++i;
    } while (--cx);
}

// orig: XP01 12AF:0217 pal_ramp_apply3(src, dst, r, g, b, count) – like pal_ramp_apply with
// one ramp per channel (ramp numbers are not checked).
void Xp01::pal_ramp_apply3(FarPtr src, FarPtr dst, std::uint16_t r, std::uint16_t g, std::uint16_t bl,
                           std::uint16_t count)
{
    if (count == 0)
        return;
    const std::uint16_t seg = core::ghidra_seg(0x12AF);
    const FarPtr t[3] = {{static_cast<std::uint16_t>(kRamps + (r << 6)), seg},
                         {static_cast<std::uint16_t>(kRamps + (g << 6)), seg},
                         {static_cast<std::uint16_t>(kRamps + (bl << 6)), seg}};
    std::uint16_t i = 0;
    do {
        for (const FarPtr& ramp : t) {
            setb(dst, i, b(ramp, b(src, i)));
            ++i;
        }
    } while (--count);
}

} // namespace bifi::engine
