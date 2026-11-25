// Bi-Fi 2 source port – XP01 module 27C7 / XP00 1840 (assembler, byte-identical up to 046Fh):
// scaling raw images. Transferred
// instruction by instruction (registers as variables, carry flags explicit); the work values
// stay where the original keeps them, in the module's code segment:
//   CS:00 source pitch, 02 destination pitch, 04 source width, 06 source height,
//   08 destination width, 0A rows left, 0C horizontal step, 0E vertical step,
//   10 vertical accumulator (word; byte in the >= 2:1 case), 12/14 saved DS/ES,
//   16 row routine (table CS:18), vertical routines in table CS:28.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {

struct Regs {
    std::uint16_t ds, si, es, di;
    bool df = false; // direction flag
};

} // namespace

class Program::Scaler {
public:
    explicit Scaler(Program& x) : x_(x), cs_{0, core::ghidra_seg(x.lay_.scale)} {}

    std::uint16_t cw(int o) const { return x_.w(cs_, o); }
    void scw(int o, std::uint16_t v) { x_.setw(cs_, o, v); }
    std::uint8_t cb(int o) const { return x_.b(cs_, o); }
    void scb(int o, std::uint8_t v) { x_.setb(cs_, o, v); }

    void movsb(Regs& r)
    {
        x_.setb({r.di, r.es}, 0, x_.b({r.si, r.ds}));
        const std::uint16_t d = r.df ? 0xFFFF : 1;
        r.si = static_cast<std::uint16_t>(r.si + d);
        r.di = static_cast<std::uint16_t>(r.di + d);
    }

    // Row routines (table CS:0018). In: DS:SI source row, ES:DI destination row; SI and DI
    // are restored to the row starts.
    void row(Regs& r, std::uint16_t addr)
    {
        switch (addr) {
        case 0x032C: { // 1:1
            std::uint16_t n = cw(8);
            r.df = false;
            for (std::uint16_t c = n; c; --c)
                movsb(r);
            r.si = static_cast<std::uint16_t>(r.si - n);
            r.di = static_cast<std::uint16_t>(r.di - n);
            break;
        }
        case 0x033B: { // 1:1 mirrored ("cld; lodsb; std; stosb")
            std::uint16_t n = cw(8);
            r.di = static_cast<std::uint16_t>(r.di + n - 1);
            for (std::uint32_t c = loops(n); c; --c) {
                std::uint8_t v = x_.b({r.si, r.ds});
                r.si = static_cast<std::uint16_t>(r.si + 1);
                x_.setb({r.di, r.es}, 0, v);
                r.di = static_cast<std::uint16_t>(r.di - 1);
            }
            r.df = true;
            r.di = static_cast<std::uint16_t>(r.di + 1);
            r.si = static_cast<std::uint16_t>(r.si - n);
            break;
        }
        case 0x034F:   // enlarge
        case 0x036E: { // enlarge mirrored
            const bool mir = addr == 0x036E;
            r.df = mir;
            const std::uint16_t bx = cw(0x0C), n = cw(8);
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + n - 1);
            const std::uint16_t bp = r.si;
            std::uint16_t dx = bx >> 1;
            for (std::uint32_t c = loops(n); c; --c) {
                movsb(r);
                const unsigned s = dx + bx;
                dx = static_cast<std::uint16_t>(s);
                const unsigned cf = s >> 16;
                r.si = static_cast<std::uint16_t>(r.si + (mir ? 1u : 0xFFFFu) + cf);
            }
            r.si = bp;
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + 1);
            else
                r.di = static_cast<std::uint16_t>(r.di - n);
            break;
        }
        case 0x038E:   // reduce, below 2:1
        case 0x03AE: { // mirrored
            const bool mir = addr == 0x03AE;
            r.df = mir;
            const std::uint16_t bx = cw(0x0C), n = cw(8);
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + n - 1);
            const std::uint16_t bp = r.si;
            std::uint16_t dx = static_cast<std::uint16_t>(0x8000 | (bx >> 1)); // stc; rcr dx, 1
            for (std::uint32_t c = loops(n); c; --c) {
                movsb(r);
                const unsigned s = dx + bx;
                dx = static_cast<std::uint16_t>(s);
                r.si = static_cast<std::uint16_t>(r.si + (mir ? 2u : 0u) + (s >> 16));
            }
            r.si = bp;
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + 1);
            else
                r.di = static_cast<std::uint16_t>(r.di - n);
            break;
        }
        case 0x03CF:   // reduce, 2:1 and more (8.8 step)
        case 0x03F9: { // mirrored
            const bool mir = addr == 0x03F9;
            r.df = mir;
            const std::uint16_t step = cw(0x0C), n = cw(8);
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + n - 1);
            const std::uint16_t bp = r.si;
            auto bh = static_cast<std::uint8_t>(step >> 8);
            const auto bl = static_cast<std::uint8_t>(step);
            movsb(r);
            std::uint16_t dx = static_cast<std::uint16_t>(bh >> 1);
            r.si = static_cast<std::uint16_t>(r.si + dx + (mir ? 1 : -1));
            dx = bh;          // xchg bh, dl (dh = 0)
            bh = static_cast<std::uint8_t>(bh >> 1);
            dx = static_cast<std::uint16_t>(mir ? dx + 1 : dx - 1);
            for (std::uint16_t c = static_cast<std::uint16_t>(n - 1); c; --c) {
                movsb(r);
                const unsigned s = bh + bl;
                bh = static_cast<std::uint8_t>(s);
                r.si = static_cast<std::uint16_t>(r.si + dx + (s >> 8));
            }
            r.si = bp;
            if (mir)
                r.di = static_cast<std::uint16_t>(r.di + 1);
            else
                r.di = static_cast<std::uint16_t>(r.di - n);
            break;
        }
        default:
            // UNVERIFIED: only the eight routines of the table CS:0018 are reachable.
            break;
        }
    }

    void call_row(Regs& r) { row(r, cw(0x16)); }

    // "loop" runs the body first: a count of 0 means 65536 passes.
    static std::uint32_t loops(std::uint16_t n) { return n ? n : 0x10000u; }

    bool dec_rows()
    {
        scw(0x0A, static_cast<std::uint16_t>(cw(0x0A) - 1));
        return cw(0x0A) != 0;
    }

    // Vertical routines (table CS:0028), AX = vertical step.
    void column(Regs& r, std::uint16_t addr, std::uint16_t ax)
    {
        const bool up = addr == 0x0105 || addr == 0x01AE || addr == 0x0272 || addr == 0x02E8;
        auto next_dst = [&](std::uint16_t d) { r.di = static_cast<std::uint16_t>(up ? r.di - d : r.di + d); };
        switch (addr) {
        case 0x00EE:
        case 0x0105: // 1:1
            do {
                call_row(r);
                r.si = static_cast<std::uint16_t>(r.si + cw(0));
                next_dst(cw(2));
            } while (dec_rows());
            return;
        case 0x011C:
        case 0x01AE: { // enlarge: duplicate destination rows until the accumulator carries
            scw(0x12, r.ds);
            scw(0x14, r.es);
            scw(0x0E, ax);
            scw(0x10, static_cast<std::uint16_t>(ax >> 1));
            call_row(r);
            for (;;) {
                // L0135 / L0191
                r.si = static_cast<std::uint16_t>(r.si + cw(0));
                ax = cw(0x0E);
                unsigned s = cw(0x10) + ax;
                scw(0x10, static_cast<std::uint16_t>(s));
                if (s >> 16) {
                    next_dst(cw(2));
                    if (!dec_rows())
                        return;
                    call_row(r); // L018C
                    continue;
                }
                // L0152: copy the last destination row
                if (!dec_rows())
                    return;
                const std::uint16_t bp = r.si;
                r.ds = cw(0x14);
                const std::uint16_t dx = cw(2), bx = cw(8);
                for (;;) {
                    r.si = r.di;
                    next_dst(dx);
                    r.df = false;
                    for (std::uint16_t c = bx; c; --c)
                        movsb(r);
                    if (!dec_rows())
                        return;
                    r.di = static_cast<std::uint16_t>(r.di - bx);
                    s = cw(0x10) + ax;
                    scw(0x10, static_cast<std::uint16_t>(s));
                    if (s >> 16)
                        break;
                }
                // L0183 / L0215
                r.ds = cw(0x12);
                next_dst(dx);
                r.si = bp;
                call_row(r); // L018C
            }
        }
        case 0x0240:
        case 0x0272: { // reduce below 2:1: skip a source row on carry
            scw(0x10, ax);
            scw(0x0E, static_cast<std::uint16_t>(ax << 1));
            for (;;) {
                call_row(r);
                if (!dec_rows())
                    return;
                next_dst(cw(2));
                const std::uint16_t dx = cw(0);
                r.si = static_cast<std::uint16_t>(r.si + dx);
                const unsigned s = cw(0x10) + cw(0x0E);
                scw(0x10, static_cast<std::uint16_t>(s));
                if (s >> 16)
                    r.si = static_cast<std::uint16_t>(r.si + dx);
            }
        }
        case 0x02A4:
        case 0x02E8: { // reduce 2:1 and more: 8.8 step, byte accumulator CS:10
            scw(0x0E, ax);
            scb(0x10, 0);
            call_row(r);
            while (dec_rows()) {
                const std::uint16_t dx = static_cast<std::uint16_t>(cb(0x10) + cw(0x0E));
                scb(0x10, static_cast<std::uint8_t>(dx));
                const auto skip = static_cast<std::uint16_t>((dx >> 8) * cw(0));
                r.si = static_cast<std::uint16_t>(r.si + skip);
                next_dst(cw(2));
                call_row(r);
            }
            return;
        }
        default:
            return; // UNVERIFIED: unreachable (table CS:0028 has only these entries)
        }
    }

    // orig: XP01 27C7:0038 scale_core (near) – AX = destination width, BX = destination height
    // (negative = mirrored), DS:SI source pixels, ES:DI destination pixels.
    void core(Regs& r, std::uint16_t ax, std::uint16_t bx)
    {
        auto absw = [](std::uint16_t v, std::uint16_t& sign) {
            sign = (v & 0x8000) ? 0xFFFF : 0;
            return static_cast<std::uint16_t>((v ^ sign) - sign);
        };
        std::uint16_t sx;
        ax = absw(ax, sx);
        scw(8, ax);
        scw(0x16, sx & 2);
        std::uint16_t dx = cw(4), cx = ax;
        if (dx < cx) {
            scw(0x16, static_cast<std::uint16_t>(cw(0x16) + 4));
            ax = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16) / cx);
        } else if (dx > cx) {
            cx = static_cast<std::uint16_t>(cx << 1);
            if (dx < cx) {
                scw(0x16, static_cast<std::uint16_t>(cw(0x16) + 8));
                ax = static_cast<std::uint16_t>(((static_cast<std::uint32_t>(dx) << 16) / cx) << 1);
            } else {
                scw(0x16, static_cast<std::uint16_t>(cw(0x16) + 0x0C));
                cx = ax;
                const std::uint32_t n = static_cast<std::uint32_t>(dx) << 8;
                ax = (n >> 16) < cx ? static_cast<std::uint16_t>(n / cx) : 0xFFFF;
            }
        }
        scw(0x0C, ax);
        scw(0x16, cw(0x18 + cw(0x16)));
        // vertical
        std::uint16_t sy;
        ax = absw(bx, sy);
        scw(0x0A, ax);
        cx = ax;
        std::uint16_t sel = sy & 8;
        if (sel) {
            const auto prod = static_cast<std::uint16_t>(static_cast<std::uint16_t>(ax - 1) * cw(2));
            r.di = static_cast<std::uint16_t>(r.di + prod);
            ax = cx;
        }
        dx = cw(6);
        cx = ax;
        if (dx != cx) {
            sel = static_cast<std::uint16_t>(sel + 2);
            if (dx < cx) {
                ax = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16) / cx);
            } else {
                sel = static_cast<std::uint16_t>(sel + 2);
                cx = static_cast<std::uint16_t>(cx << 1);
                if (dx < cx) {
                    ax = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16) / cx);
                } else {
                    sel = static_cast<std::uint16_t>(sel + 2);
                    cx = ax;
                    const std::uint32_t n = static_cast<std::uint32_t>(dx) << 8;
                    ax = (n >> 16) < cx ? static_cast<std::uint16_t>(n / cx) : 0xFFFF;
                }
            }
        }
        column(r, cw(0x28 + sel), ax);
    }

private:
    Program& x_;
    FarPtr cs_;
};

// orig: XP01 27C7:0470 sprite_scale(src, dst, max, sx, sy) – scales a raw image by sx/256,
// sy/256 (negative = mirrored): new size (|s| * w + 0x7F) >> 8. Writes FFFFh FFFFh first;
// returns the byte size (+8 header) or 0 (overflow, empty, larger than max).
std::uint16_t Xp01::sprite_scale(FarPtr src, FarPtr dst, std::uint16_t max, std::int16_t sx, std::int16_t sy)
{
    Scaler s(*this);
    Regs r{src.seg, src.off, dst.seg, dst.off};
    const std::uint16_t w0 = w(src, 0), h0 = w(src, 2);
    r.si = static_cast<std::uint16_t>(r.si + 4);
    s.scw(4, w0);
    s.scw(0, w0);
    s.scw(6, h0);
    setw({r.di, r.es}, 0, 0xFFFF);
    setw({r.di, r.es}, 2, 0xFFFF);
    auto scaled = [](std::int16_t f, std::uint16_t n, std::uint16_t& sign, bool& ovf) {
        sign = f < 0 ? 0xFFFF : 0;
        const auto a = static_cast<std::uint16_t>((static_cast<std::uint16_t>(f) ^ sign) - sign);
        const std::uint32_t p = static_cast<std::uint32_t>(a) * n + 0x7F;
        ovf = (p >> 24) != 0;
        return static_cast<std::uint16_t>(p >> 8);
    };
    std::uint16_t cx, bx;
    bool ovf;
    const std::uint16_t nw = scaled(sx, w0, cx, ovf);
    if (ovf)
        return 0;
    s.scw(2, nw);
    setw({r.di, r.es}, 0, nw);
    const std::uint16_t nh = scaled(sy, h0, bx, ovf);
    if (ovf)
        return 0;
    setw({r.di, r.es}, 2, nh);
    const std::uint32_t area = static_cast<std::uint32_t>(nh) * nw;
    if (area >> 16)
        return 0;
    auto ax = static_cast<std::uint16_t>(area);
    if (ax == 0)
        return 0;
    if (ax > 0xFFF7)
        return 0;
    ax = static_cast<std::uint16_t>(ax + 8);
    if (max < ax)
        return 0;
    const std::uint16_t size = ax;
    r.di = static_cast<std::uint16_t>(r.di + 4);
    setw({r.di, r.es}, 0, w({r.si, r.ds}, 0)); // movsw ×2: type and rest of the header
    setw({r.di, r.es}, 2, w({r.si, r.ds}, 2));
    r.si = static_cast<std::uint16_t>(r.si + 4);
    r.di = static_cast<std::uint16_t>(r.di + 4);
    s.core(r, static_cast<std::uint16_t>((nw ^ cx) - cx), static_cast<std::uint16_t>((nh ^ bx) - bx));
    return size;
}

// orig: XP01 27C7:0430 / XP00 1840:0430 scale_block(src, dst, sw, sh, spitch, dw, dh, dpitch)
void Program::scale_block(FarPtr src, FarPtr dst, std::uint16_t sw, std::uint16_t sh, std::uint16_t spitch,
                       std::int16_t dw, std::int16_t dh, std::uint16_t dpitch)
{
    Scaler s(*this);
    s.scw(4, sw);
    s.scw(6, sh);
    s.scw(0, spitch);
    s.scw(2, dpitch);
    Regs r{src.seg, src.off, dst.seg, dst.off};
    s.core(r, static_cast<std::uint16_t>(dw), static_cast<std::uint16_t>(dh));
}

} // namespace bifi::engine
