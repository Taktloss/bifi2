// Bi-Fi 2 source port – XP01 module 1E17: text helpers of the dialog system (hand-written
// assembler, register conventions modelled). Control codes 01/02/03 are followed by one
// parameter byte. Doc: docs/modules/dialog.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
std::uint32_t dxax(std::uint16_t dx, std::uint16_t ax) { return static_cast<std::uint32_t>(dx) << 16 | ax; }
} // namespace

// orig: XP01 1E17:000A text_len_codes (near, ES:DI) – length up to the terminator; the
// parameter byte after 01/02/03 never terminates.
std::uint16_t Xp01::text_len_codes(FarPtr s)
{
    std::uint16_t bx = 0;
    for (;;) {
        const std::uint8_t al = b(s);
        s.off = static_cast<std::uint16_t>(s.off + 1);
        if (al > 3) {
            ++bx;
            continue;
        }
        if (al == 0)
            return bx;
        s.off = static_cast<std::uint16_t>(s.off + 1);
        bx = static_cast<std::uint16_t>(bx + 2);
    }
}

// orig: XP01 1E17:002D text_expand(table, src, dst, max) – copies src (without terminator)
// and replaces 02 n by the string table[n] (only if it fits completely; otherwise the copy
// ends). Returns ax = count (an insertion counts 2), dx = bytes written.
std::uint32_t Xp01::text_expand(FarPtr table, FarPtr src, FarPtr dst, std::uint16_t max)
{
    std::uint16_t dx = max, cx = 0;
    auto put = [&](std::uint8_t v) {
        setb(dst, 0, v);
        dst.off = static_cast<std::uint16_t>(dst.off + 1);
    };
    while (dx != 0) {
        const std::uint8_t al = b(src);
        src.off = static_cast<std::uint16_t>(src.off + 1);
        if (al > 0x1F || (al > 3)) {
            put(al);
            ++cx;
            --dx;
            continue;
        }
        if (al == 0)
            break;
        if (al == 2) {
            const std::uint8_t n = b(src);
            src.off = static_cast<std::uint16_t>(src.off + 1);
            FarPtr ins = ptr(table, static_cast<std::uint16_t>(n << 2));
            const std::uint16_t len = text_len_codes(ins);
            if (dx < len)
                break;
            dx = static_cast<std::uint16_t>(dx - len);
            for (std::uint16_t i = 0; i < len; ++i) {
                put(b(ins));
                ins.off = static_cast<std::uint16_t>(ins.off + 1);
            }
            cx = static_cast<std::uint16_t>(cx + 2);
            continue;
        }
        if (dx < 2) // 01 x / 03 x
            break;
        put(al);
        put(b(src));
        src.off = static_cast<std::uint16_t>(src.off + 1);
        cx = static_cast<std::uint16_t>(cx + 2);
        dx = static_cast<std::uint16_t>(dx - 2);
    }
    return dxax(static_cast<std::uint16_t>(max - dx), cx);
}

// Shared loop of 1E17:00B5/0100/014F: copy until \0 or a stop character; 01/02/03 with their
// parameter byte. Returns ax = count, dx = bytes written.
std::uint32_t Xp01::text_copy_until(FarPtr src, FarPtr dst, std::uint16_t max, bool stop_lf, bool stop_space)
{
    std::uint16_t dx = max, cx = 0;
    while (dx != 0) {
        const std::uint8_t al = b(src);
        src.off = static_cast<std::uint16_t>(src.off + 1);
        const bool normal = stop_space ? al > 0x20 : al > 0x1F;
        if (!normal) {
            if (al == 0 || al == 0x0D || (stop_lf && al == 0x0A) || (stop_space && al == 0x20))
                break;
            if (al <= 3) {
                if (dx < 2)
                    break;
                setb(dst, 0, al);
                setb(dst, 1, b(src));
                src.off = static_cast<std::uint16_t>(src.off + 1);
                dst.off = static_cast<std::uint16_t>(dst.off + 2);
                cx = static_cast<std::uint16_t>(cx + 2);
                dx = static_cast<std::uint16_t>(dx - 2);
                continue;
            }
        }
        setb(dst, 0, al);
        dst.off = static_cast<std::uint16_t>(dst.off + 1);
        ++cx;
        --dx;
    }
    return dxax(static_cast<std::uint16_t>(max - dx), cx);
}

// orig: XP01 1E17:00B5 text_copy_to_cr(src, dst, max) – up to \0 or \r.
std::uint32_t Xp01::text_copy_to_cr(FarPtr src, FarPtr dst, std::uint16_t max)
{
    return text_copy_until(src, dst, max, false, false);
}

// orig: XP01 1E17:0100 text_copy_line(src, dst, max) – up to \0, \n or \r.
std::uint32_t Xp01::text_copy_line(FarPtr src, FarPtr dst, std::uint16_t max)
{
    return text_copy_until(src, dst, max, true, false);
}

// orig: XP01 1E17:014F text_copy_word(src, dst, max) – up to \0, \n, \r or a space.
std::uint32_t Xp01::text_copy_word(FarPtr src, FarPtr dst, std::uint16_t max)
{
    return text_copy_until(src, dst, max, true, true);
}

// orig: XP01 1E17:01A0 text_measure(s, n, spacing) – up to n bytes or the first control code
// other than 01/03 (their parameter is skipped; 01/03 use up three of n). ax = count (codes
// 2), dx = width = Σ (glyph width + spacing) − spacing (glyphs of width 0 add nothing).
std::uint32_t Xp01::text_measure(FarPtr s, std::uint16_t n, std::int16_t spacing)
{
    std::uint16_t bx = 0, cx = 0, dx = 0;
    ++n;
    for (;;) {
        if (--n == 0)
            break;
    next:
        const std::uint8_t al = b(s);
        s.off = static_cast<std::uint16_t>(s.off + 1);
        if (al > 0x1F) {
            ++cx;
            const std::uint16_t w = static_cast<std::uint16_t>(char_width(al));
            if (w != 0) {
                dx = static_cast<std::uint16_t>(dx + w);
                bx = static_cast<std::uint16_t>(spacing);
                dx = static_cast<std::uint16_t>(dx + bx);
            }
            continue;
        }
        if (al != 1 && al != 3)
            break;
        s.off = static_cast<std::uint16_t>(s.off + 1);
        cx = static_cast<std::uint16_t>(cx + 2);
        const bool borrow = n < 2;
        n = static_cast<std::uint16_t>(n - 2);
        if (!borrow)
            goto next;
        cx = static_cast<std::uint16_t>(cx - 2);
        break;
    }
    return dxax(static_cast<std::uint16_t>(dx - bx), cx);
}

// orig: XP01 1E17:01FB text_flatten(s) – in place: \n, \r → space, 03 x → two spaces (01/02
// with parameter kept), then runs of spaces collapsed, leading and trailing ones removed.
void Xp01::text_flatten(FarPtr s)
{
    FarPtr si = s, di = s;
    auto adv = [](FarPtr& p, std::uint16_t n = 1) { p.off = static_cast<std::uint16_t>(p.off + n); };
    if (b(si) == 0)
        return;
    for (;;) {
        const std::uint8_t al = b(si);
        adv(si);
        if (al > 0x1F) {
            adv(di);
            continue;
        }
        if (al == 0)
            break;
        if (al <= 3) {
            adv(si);
            if (al == 3) {
                setb(di, 0, 0x20);
                setb(di, 1, 0x20);
            }
            adv(di, 2);
            continue;
        }
        if (al == 0x0A || al == 0x0D) {
            setb(di, 0, 0x20);
            adv(di);
            continue;
        }
        adv(di);
    }
    si = s;
    di = s;
    auto load = [&] {
        const std::uint8_t v = b(si);
        adv(si);
        return v;
    };
    auto store = [&](std::uint8_t v) {
        setb(di, 0, v);
        adv(di);
    };
    std::uint8_t al;
    do { // 0246: skip leading spaces
        al = load();
        if (al == 0) {
            store(0);
            return;
        }
    } while (al == 0x20);
    for (;;) { // 0255
        if (al > 0x20) {
            store(al);
            al = load();
            continue;
        }
        if (al == 0x20) { // 0265
            store(al);
            al = load();
            while (al == 0x20)
                al = load();
            if (al == 0) {
                di.off = static_cast<std::uint16_t>(di.off - 1);
                store(0);
                return;
            }
            continue;
        }
        if (al == 0) {
            store(0);
            return;
        }
        if (al <= 3) { // 0251: code and parameter
            store(al);
            al = load();
        }
        store(al); // 0253
        al = load();
    }
}

} // namespace bifi::engine
