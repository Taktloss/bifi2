// Bi-Fi 2 source port – XP01 module 3044 (assembler): string routines.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <algorithm>

namespace bifi::engine {

// orig: XP01 3044:000C / XP00 1D22:000A wstrlen – despite the name: number of uint32 entries before the first
// zero dword (scans zero words; a zero word at an odd word index does not end the scan).
std::uint16_t Program::wstrlen(FarPtr s)
{
    std::uint16_t n = 0;
    while (w(s, 4 * n) != 0 || w(s, 4 * n + 2) != 0)
        ++n;
    return n;
}

// orig: XP01 3044:0296 / XP00 1D22:0240 str_len
std::uint16_t Program::str_len(FarPtr s)
{
    std::uint16_t n = 0;
    while (b(s, n))
        ++n;
    return n;
}

// orig: XP01 3044:0032 / XP00 1D22:0030 str_rfind(s, c) – last c, or s + strlen(s); empty string -> s.
FarPtr Program::str_rfind(FarPtr s, std::uint8_t c)
{
    std::uint16_t len = str_len(s);
    for (std::uint16_t i = len; i-- > 0;)
        if (b(s, i) == c)
            return s + i;
    return s + len;
}

// orig: XP01 3044:0062 str_find(s, c) – first c, or s + strlen(s).
FarPtr Program::str_find(FarPtr s, std::uint8_t c)
{
    std::uint16_t len = str_len(s);
    for (std::uint16_t i = 0; i < len; ++i)
        if (b(s, i) == c)
            return s + i;
    return s + len;
}

// orig: XP01 3044:00BA / XP00 1D22:008A str_copy_n(src, dst, n) – copies min(strlen(src) + 1, n) bytes.
void Program::str_copy_n(FarPtr src, FarPtr dst, std::uint16_t n)
{
    std::uint16_t len = static_cast<std::uint16_t>(str_len(src) + 1);
    if (len > n)
        len = n;
    for (std::uint16_t i = 0; i < len; ++i)
        setb(dst, i, b(src, i));
}

// orig: XP01 3044:00E8 / XP00 1D22:00B8 str_copy(src, dst)
void Program::str_copy(FarPtr src, FarPtr dst)
{
    std::uint16_t len = static_cast<std::uint16_t>(str_len(src) + 1);
    for (std::uint16_t i = 0; i < len; ++i)
        setb(dst, i, b(src, i));
}

// orig: XP01 3044:014C str_cat(dst, src) – returns a pointer to the new end (the 0 byte).
FarPtr Program::str_cat(FarPtr dst, FarPtr src)
{
    FarPtr e = dst + str_len(dst);
    std::uint16_t i = 0;
    for (;; ++i) {
        std::uint8_t c = b(src, i);
        setb(e, i, c);
        if (!c)
            break;
    }
    return e + i;
}

// orig: XP01 3044:010E / XP00 1D22:00DE str_cmp(a, b) – compares up to the shorter length incl. the 0 byte;
// 0 equal, 1 if a > b (unsigned bytes), -1 otherwise.
std::int16_t Program::str_cmp(FarPtr a, FarPtr b)
{
    const std::uint16_t n = std::min<std::uint16_t>(static_cast<std::uint16_t>(str_len(a) + 1),
                                                    static_cast<std::uint16_t>(str_len(b) + 1));
    for (std::uint16_t i = 0; i < n; ++i) {
        std::uint8_t x = this->b(a, i), y = this->b(b, i);
        if (x != y)
            return x > y ? 1 : -1;
    }
    return 0;
}

// orig: XP01 3044:0272 / XP00 1D22:021C str_upper(s) – in place through the table CS:0172
// (XP00 CS:011C) (xlat) until the TRANSLATED byte is 0; returns s.
FarPtr Program::str_upper(FarPtr s)
{
    const FarPtr table{lay_.upper_tab, core::ghidra_seg(lay_.strings)};
    for (std::uint16_t i = 0;; ++i) {
        std::uint8_t c = this->b(table, b(s, i));
        setb(s, i, c);
        if (!c)
            return s;
    }
}

} // namespace bifi::engine
