// Bi-Fi 2 source port – XP01 module 306F (assembler): memory block routines.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 306F:0000 / XP00 1D47:000A mem_set(dst, v, n) – offsets wrap inside the segment.
void Program::mem_set(FarPtr dst, std::uint8_t v, std::uint16_t n)
{
    for (std::uint16_t i = 0; i < n; ++i)
        setb(dst, i, v);
}

// orig: XP01 306F:001E / XP00 1D47:0028 mem_copy(src, dst, n) – source first; "rep movsw" then one byte.
void Program::mem_copy(FarPtr src, FarPtr dst, std::uint16_t n)
{
    std::uint16_t i = 0;
    for (std::uint16_t k = 0; k < n / 2; ++k, i = static_cast<std::uint16_t>(i + 2)) {
        std::uint16_t v = w(src, i);
        setw(dst, i, v);
    }
    if (n & 1)
        setb(dst, i, b(src, i));
}

// orig: XP01 306F:0042 / XP00 1D47:004C mem_cmp_len(a, b, n) – length of the equal prefix; n < 0 compares
// backwards from the given addresses ("std", n = -n).
std::int16_t Program::mem_cmp_len(FarPtr a, FarPtr bp, std::int16_t n)
{
    int step = n < 0 ? -1 : 1;
    std::uint16_t cnt = static_cast<std::uint16_t>(n < 0 ? -n : n);
    std::uint16_t k = 0;
    while (k < cnt && b(a, step * k) == b(bp, step * k))
        ++k;
    return static_cast<std::int16_t>(k);
}

} // namespace bifi::engine
