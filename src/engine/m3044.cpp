// Bi-Fi 2 source port – XP01 module 3044 (assembler): string routines.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 3044:000C wstrlen – despite the name: number of uint32 entries before the first
// zero dword (scans zero words; a zero word at an odd word index does not end the scan).
std::uint16_t Xp01::wstrlen(FarPtr s)
{
    std::uint16_t n = 0;
    while (w(s, 4 * n) != 0 || w(s, 4 * n + 2) != 0)
        ++n;
    return n;
}

// orig: XP01 3044:0296 str_len
std::uint16_t Xp01::str_len(FarPtr s)
{
    std::uint16_t n = 0;
    while (b(s, n))
        ++n;
    return n;
}

// orig: XP01 3044:0032 str_rfind(s, c) – last c, or s + strlen(s); empty string -> s.
FarPtr Xp01::str_rfind(FarPtr s, std::uint8_t c)
{
    std::uint16_t len = str_len(s);
    for (std::uint16_t i = len; i-- > 0;)
        if (b(s, i) == c)
            return s + i;
    return s + len;
}

// orig: XP01 3044:0062 str_find(s, c) – first c, or s + strlen(s).
FarPtr Xp01::str_find(FarPtr s, std::uint8_t c)
{
    std::uint16_t len = str_len(s);
    for (std::uint16_t i = 0; i < len; ++i)
        if (b(s, i) == c)
            return s + i;
    return s + len;
}

// orig: XP01 3044:00BA str_copy_n(src, dst, n) – copies min(strlen(src) + 1, n) bytes.
void Xp01::str_copy_n(FarPtr src, FarPtr dst, std::uint16_t n)
{
    std::uint16_t len = static_cast<std::uint16_t>(str_len(src) + 1);
    if (len > n)
        len = n;
    for (std::uint16_t i = 0; i < len; ++i)
        setb(dst, i, b(src, i));
}

// orig: XP01 3044:00E8 str_copy(src, dst)
void Xp01::str_copy(FarPtr src, FarPtr dst)
{
    std::uint16_t len = static_cast<std::uint16_t>(str_len(src) + 1);
    for (std::uint16_t i = 0; i < len; ++i)
        setb(dst, i, b(src, i));
}

// orig: XP01 3044:014C str_cat(dst, src) – returns a pointer to the new end (the 0 byte).
FarPtr Xp01::str_cat(FarPtr dst, FarPtr src)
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

} // namespace bifi::engine
