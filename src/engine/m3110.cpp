// Bi-Fi 2 source port – XP01 segments 3110/3122/3177: Turbo C 2.01 printf family
// (__LONGTOA, __VPRINTER, sprintf, vsprintf). Analysis: docs/modules/printf.md.
// The class table (DS:1907), hex digits (DS:18F7) and "(null)" (DS:18F0) are read from the
// loaded program image.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <array>
#include <stdexcept>

namespace bifi::engine {

namespace {

// Locals of __VPRINTER relative to BP. Output buffer bp-52h..bp-03h (80 bytes). On an overrun
// (docs/modules/printf.md) the original writes on into the word local [bp-2] (index 50h/51h,
// only used for floats) and the saved BP (index 52h/53h) – harmless, because sprintf restores
// its own BP from its frame. Index 54h would be the return address.
constexpr std::size_t kOutSize = 0x54;
// Number buffer: index 0 = bp-87h (the 'p' conversion starts at bp-86h, numbers at bp-85h).
constexpr std::size_t kNumBase = 1; // bp-86h

} // namespace

// orig: XP01 3110:0007 tc_longtoa (__LONGTOA, pascal) – digits of v in radix (2…36) to out,
// '-' first if signed and negative, digits ≥ 10 as base + d − 10. Returns the bytes written
// including the terminating NUL. Invalid radix: only the NUL.
std::size_t Xp01::tc_longtoa_into(std::uint8_t* out, std::uint32_t v, std::uint16_t radix, bool sgn, std::uint8_t base)
{
    std::size_t n = 0;
    if (radix <= 0x24 && (radix & 0xFF) >= 2) {
        if (static_cast<std::int32_t>(v) < 0 && sgn) {
            out[n++] = '-';
            v = 0u - v;
        }
        std::array<std::uint8_t, 0x22> dig{};
        std::size_t k = 0;
        do { // first division always happens (also for v = 0)
            dig[k++] = static_cast<std::uint8_t>(v % radix);
            v /= radix;
        } while (v);
        while (k) {
            std::uint8_t d = dig[--k];
            out[n++] = static_cast<std::uint8_t>(d < 10 ? d + '0' : d - 10 + base);
        }
    }
    out[n++] = 0;
    return n;
}

// orig: XP01 3177:000B tc_strputn – output callback of sprintf: memcpy(*outp, src, n)
// (3120:0003), then the offset word of *outp += n and **outp = 0. Returns 0 (unused).
void Xp01::tc_strputn(FarPtr outp, const std::uint8_t* src, std::uint16_t n)
{
    FarPtr dst = ptr(outp);
    for (std::uint16_t i = 0; i < n; ++i)
        setb(dst, i, src[i]);
    setw(outp, 0, static_cast<std::uint16_t>(dst.off + n));
    setb(ptr(outp), 0, 0);
}

// orig: XP01 3122:0034 tc_vprinter (__VPRINTER, pascal) – printf core. In XP01 the callback is
// always tc_strputn (callers 3177:0040/0068), so it is fixed here; outp is its far argument.
// Returns the number of bytes passed to the callback (word [bp-56h]).
std::int16_t Xp01::tc_vprinter(FarPtr args, FarPtr fmt, FarPtr outp)
{
    std::array<std::uint8_t, kOutSize> ob{};
    std::uint16_t total = 0;   // [bp-56h]
    std::int8_t cnt = 0x50;    // [bp-53h], signed byte
    std::uint16_t di = 0;      // output position (index into ob)

    auto flush = [&] { // 3122:005E
        tc_strputn(outp, ob.data(), di);
        cnt = 0x50;
        total = static_cast<std::uint16_t>(total + di);
        di = 0;
    };
    auto store = [&](std::uint8_t c) {
        if (di >= kOutSize)
            throw std::logic_error("tc_vprinter: output buffer overrun reaches the return address (original crashes)");
        ob[di++] = c;
    };
    // 3122:0055: Original quirk – flushes while the counter is still positive (jle → ret), so
    // every character goes out at once; at counter ≤ 0 it does not flush at all.
    auto put = [&](std::uint8_t c) {
        store(c);
        cnt = static_cast<std::int8_t>(cnt - 1);
        if (cnt > 0)
            flush();
    };
    // Literal characters (009F) and the string copy loop (04DF): flush when the counter ≤ 0.
    auto put_buf = [&](std::uint8_t c) {
        store(c);
        cnt = static_cast<std::int8_t>(cnt - 1);
        if (cnt <= 0)
            flush();
    };
    auto next_arg = [&]() -> std::uint16_t {
        std::uint16_t v = w(args);
        args.off = static_cast<std::uint16_t>(args.off + 2);
        return v;
    };
    // 3122:0048: repne scasb with CX = FFFFh, result ~CX − 1.
    auto strlen16 = [](auto&& at) -> std::uint16_t {
        std::uint16_t cx = 0xFFFF;
        std::uint16_t i = 0;
        while (cx) {
            --cx;
            if (at(i++) == 0)
                break;
        }
        return static_cast<std::uint16_t>(static_cast<std::uint16_t>(~cx) - 1);
    };

    std::array<std::uint8_t, 0x31> nb{}; // bp-87h … bp-57h
    FarPtr si = fmt;
    for (;;) {
        std::uint8_t c = b(si);
        si.off = static_cast<std::uint16_t>(si.off + 1);
        if (c == 0)
            break;
        if (c != '%') {
            put_buf(c);
            continue;
        }
        const FarPtr pct = si; // [bp-88h]
        c = b(si);
        si.off = static_cast<std::uint16_t>(si.off + 1);
        if (c == '%') {
            put_buf(c);
            continue;
        }
        std::int16_t zpad = 0;        // [bp-8Ah]
        std::uint16_t flags = 0x20;   // [bp-96h]: 1 '#', 2 '-', 4 value ≠ 0, 8 '0', 10h long,
                                      // 20h far data, 40h "0x" prefix, 80h/100h float sizes
        std::uint8_t sign = 0;        // [bp-8Bh]
        std::int16_t width = -1;      // [bp-90h]
        std::int16_t prec = -1;       // [bp-8Eh]
        std::uint8_t state = 0;       // CH
        std::uint8_t conv = 0;        // [bp-92h]

        // Source of the converted text: number buffer or (for %s) memory.
        bool src_mem = false;
        FarPtr smem{};
        std::size_t sidx = 0;
        std::uint16_t cx = 0;
        auto src_at = [&](std::uint16_t i) -> std::uint8_t {
            return src_mem ? b(smem, i) : nb.at(sidx + i);
        };

        enum class Go { Next, Invalid, Integer, Pointer, Char, String, Count, Float } go = Go::Next;
        std::uint8_t radix = 0, base = 0;
        bool sgn = false;
        std::uint8_t cls = 0;
        for (;;) { // 3122:00DE
            auto k = static_cast<std::uint8_t>(c - 0x20);
            if (k >= 0x60) {
                go = Go::Invalid;
                break;
            }
            cls = b(FarPtr{0x1907, ds.seg()}, k);
            if (cls > 0x17) {
                go = Go::Invalid;
                break;
            }
            bool done = false;
            switch (cls) {
            case 0: // 014E ' ' / '+'
                if (state > 0) { go = Go::Invalid; done = true; break; }
                if (sign != '+')
                    sign = c;
                break;
            case 1: // 0136
                if (state > 0) { go = Go::Invalid; done = true; break; }
                flags |= 1;
                break;
            case 3: // 0142
                if (state > 0) { go = Go::Invalid; done = true; break; }
                flags |= 2;
                break;
            case 2: { // 018F '*' (argument consumed even if the position is invalid)
                auto v = static_cast<std::int16_t>(next_arg());
                if (state < 2) {
                    width = v;
                    state = 3;
                } else if (state == 4) {
                    prec = v;
                    ++state;
                } else {
                    go = Go::Invalid;
                    done = true;
                }
                break;
            }
            case 4: // 01B7 '.'
                if (state >= 4) { go = Go::Invalid; done = true; break; }
                state = 4;
                break;
            case 9: // 0175 '0'
                if (state == 0) {
                    if (!(flags & 2)) { // ignored after '-'
                        flags |= 8;
                        state = 1;
                    }
                    break;
                }
                [[fallthrough]];
            case 5: { // 01C1 digit
                auto dv = static_cast<std::int16_t>(static_cast<std::int8_t>(c - '0'));
                if (state <= 2) {
                    state = 2;
                    std::int16_t old = width;
                    width = dv;
                    if (old >= 0)
                        width = static_cast<std::int16_t>(width + old * 10);
                } else if (state == 4) {
                    std::int16_t old = prec;
                    prec = dv;
                    if (old >= 0)
                        prec = static_cast<std::int16_t>(prec + old * 10);
                } else {
                    go = Go::Invalid;
                    done = true;
                }
                break;
            }
            case 6: // 0203
                flags |= 0x10;
                state = 5;
                break;
            case 7: // 020D
                flags = static_cast<std::uint16_t>((flags | 0x100) & ~0x10);
                state = 5;
                break;
            case 8: // 021D
                flags = static_cast<std::uint16_t>((flags & ~0x10) | 0x80);
                state = 5;
                break;
            case 22: // 0161 near
                flags &= ~0x20;
                state = 5;
                break;
            case 23: // 016B far
                flags |= 0x20;
                state = 5;
                break;
            case 10: radix = 10; sgn = true; go = Go::Integer; done = true; break;   // 0253
            case 11: radix = 8; sign = 0; go = Go::Integer; done = true; break;      // 022D
            case 12: radix = 10; go = Go::Integer; done = true; break;               // 0231 (sign kept)
            case 13: radix = 16; sign = 0; go = Go::Integer; done = true; break;     // 0235
            case 14: go = Go::Pointer; done = true; break;                           // 02DD
            case 15: go = Go::Float; done = true; break;                             // 0396
            case 16: go = Go::Char; done = true; break;                              // 0333
            case 17: go = Go::String; done = true; break;                            // 0355
            case 18: go = Go::Count; done = true; break;                             // 04FF
            default: go = Go::Invalid; done = true; break;                           // 052E
            }
            if (done)
                break;
            c = b(si);
            si.off = static_cast<std::uint16_t>(si.off + 1);
        }

        if (go == Go::Invalid) { // 052E: '%' and the rest of the format verbatim
            si = pct;
            put('%');
            for (;;) {
                std::uint8_t x = b(si);
                si.off = static_cast<std::uint16_t>(si.off + 1);
                if (!x)
                    break;
                put(x);
            }
            break;
        }
        if (go == Go::Float) // 0396 → 1000:04E4 (__realcvt); XP01 never formats floats
            throw std::logic_error("tc_vprinter: floating point conversion not ported");
        conv = c;
        if (go == Go::Count) { // 04FF
            FarPtr p = (flags & 0x20) ? ptr(args) : FarPtr{w(args), ds.seg()};
            args.off = static_cast<std::uint16_t>(args.off + ((flags & 0x20) ? 4 : 2));
            setw(p, 0, static_cast<std::uint16_t>(static_cast<std::uint8_t>(0x50 - static_cast<std::uint8_t>(cnt)) + total));
            continue;
        }

        // Paths joining at 03F9 / 0414 / 0430 / 0433.
        enum class At { L3F9, L409, L414, L433 } at = At::L3F9;
        std::int16_t dx = 0;
        if (go == Go::Integer) { // 0240 / 0253 / 0265
            if (radix == 16)
                base = static_cast<std::uint8_t>(0xE9 + c);
            else
                base = static_cast<std::uint8_t>(cls * 2);
            std::uint16_t lo = next_arg();
            std::uint16_t hi = sgn ? static_cast<std::uint16_t>(static_cast<std::int16_t>(lo) >> 15) : 0;
            if (flags & 0x10)
                hi = next_arg();
            if (lo == 0 && hi == 0) {
                if (prec == 0) { // 028D: only the field width
                    auto n = static_cast<std::uint16_t>(width);
                    if (n != 0 && n != 0xFFFF) {
                        std::uint8_t pad = (flags & 8) ? '0' : ' ';
                        do
                            put(pad);
                        while (--n);
                    }
                    continue;
                }
            } else {
                flags |= 4;
            }
            sidx = kNumBase + 1; // bp-85h
            tc_longtoa_into(nb.data() + sidx, static_cast<std::uint32_t>(hi) << 16 | lo, radix, sgn, base);
            if (prec > 0) {
                dx = prec;
                at = At::L409;
            }
        } else if (go == Go::Pointer) { // 02DD
            sidx = kNumBase; // bp-86h
            std::size_t o = sidx;
            auto hex4 = [&](std::uint16_t v) { // 3122:0009
                for (int sh = 12; sh >= 0; sh -= 4)
                    nb.at(o++) = b(FarPtr{0x18F7, ds.seg()}, (v >> sh) & 0xF);
            };
            std::uint16_t off = next_arg();
            if (flags & 0x20) {
                hex4(next_arg());
                nb.at(o++) = ':';
            }
            hex4(off);
            nb.at(o) = 0;
            flags &= ~4;
        } else if (go == Go::Char) { // 0333
            nb.at(kNumBase + 1) = static_cast<std::uint8_t>(next_arg());
            nb.at(kNumBase + 2) = 0;
            sidx = kNumBase + 1;
            cx = 1;
            at = At::L433;
        } else if (go == Go::String) { // 0355
            FarPtr p;
            bool null;
            if (!(flags & 0x20)) {
                p = FarPtr{next_arg(), ds.seg()};
                null = p.off == 0;
            } else {
                p = ptr(args);
                args.off = static_cast<std::uint16_t>(args.off + 4);
                null = (p.off | p.seg) == 0;
            }
            if (null)
                p = FarPtr{0x18F0, ds.seg()};
            src_mem = true;
            smem = p;
            cx = strlen16([&](std::uint16_t i) { return b(p, i); });
            if (cx > static_cast<std::uint16_t>(prec))
                cx = static_cast<std::uint16_t>(prec);
            at = At::L433;
        }

        if (at == At::L3F9) { // 03F9
            if ((flags & 8) && width > 0) {
                dx = width;
                at = At::L409;
            } else {
                at = At::L414;
            }
        }
        if (at == At::L409) { // 0409
            dx = static_cast<std::int16_t>(dx - strlen16(src_at));
            if (dx > 0)
                zpad = dx;
            at = At::L414;
        }
        if (at == At::L414) { // 0414
            if (sign && nb.at(sidx) != '-') {
                bool borrow = zpad == 0;
                zpad = static_cast<std::int16_t>(zpad - 1 + (borrow ? 1 : 0));
                nb.at(--sidx) = sign;
            }
            cx = strlen16(src_at); // 0430
        }

        // 0433: emit
        std::uint16_t s = 0; // offset into the source
        auto bx = static_cast<std::int16_t>(width);
        if ((flags & 5) == 5) {
            if (conv == 'o') {
                if (zpad <= 0)
                    zpad = 1;
            } else if (conv == 'x' || conv == 'X') {
                flags |= 0x40;
                bx = static_cast<std::int16_t>(bx - 2);
                zpad = static_cast<std::int16_t>(zpad - 2);
                if (zpad < 0)
                    zpad = 0;
            }
        }
        cx = static_cast<std::uint16_t>(cx + zpad);
        if (!(flags & 2)) {
            while (bx > static_cast<std::int16_t>(cx)) {
                put(' ');
                bx = static_cast<std::int16_t>(bx - 1);
            }
        }
        if (flags & 0x40) {
            put('0');
            put(conv);
        }
        if (zpad > 0) {
            cx = static_cast<std::uint16_t>(cx - zpad);
            bx = static_cast<std::int16_t>(bx - zpad);
            std::uint8_t a = src_at(s);
            if (a == '-' || a == ' ' || a == '+') {
                put(a);
                ++s;
                --cx;
                bx = static_cast<std::int16_t>(bx - 1);
            }
            for (auto n = static_cast<std::uint16_t>(zpad); n; --n)
                put('0');
        }
        if (cx) {
            bx = static_cast<std::int16_t>(bx - static_cast<std::int16_t>(cx));
            do
                put_buf(src_at(s++));
            while (--cx);
        }
        if (bx > 0) {
            for (auto n = static_cast<std::uint16_t>(bx); n; --n)
                put(' ');
        }
    }
    if (cnt < 0x50) // 0544
        flush();
    return static_cast<std::int16_t>(total);
}

// orig: XP01 3177:0068 tc_vsprintf
std::int16_t Xp01::tc_vsprintf(FarPtr buf, FarPtr fmt, FarPtr args)
{
    setb(buf, 0, 0);
    // The original passes &buf (its own stack argument) to the callback.
    const FarPtr outp{0x0BF8, core::kScratchSeg};
    setptr(outp, 0, buf);
    return tc_vprinter(args, fmt, outp);
}

// orig: XP01 3177:0040 tc_sprintf – the variadic words are placed in scratch 9F00:0C00
// (on the stack in the original).
std::int16_t Xp01::tc_sprintf(FarPtr buf, FarPtr fmt, std::span<const std::uint16_t> args)
{
    if (args.size() > 0x80)
        throw std::logic_error("tc_sprintf: too many arguments");
    const FarPtr ap{0x0C00, core::kScratchSeg};
    for (std::size_t i = 0; i < args.size(); ++i)
        setw(ap, static_cast<int>(2 * i), args[i]);
    return tc_vsprintf(buf, fmt, ap);
}

} // namespace bifi::engine
