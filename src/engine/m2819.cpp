// Bi-Fi 2 source port – XP01 module 2819 (assembler): mouse, keyboard, the self-drawn mouse
// cursor (directly in A000), hotspot zones and the input event DS:19A6. Doc:
// docs/modules/input.md.
//
// The module passes values between its near routines in registers and flags (e.g.
// cursor_clip returns CF/ZF and a prepared register set); those routines are transferred
// instruction by instruction with the registers as variables. State stays where the
// original keeps it: data in DGROUP (DS:0394…04A0, 1980…19BC), the keyboard ring, key
// states and maps in the code segment (CS:0450…04C2, 06D0…0713).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"
#include "engine/framereplay.h"

namespace bifi::engine {

namespace {

struct Regs {
    std::uint16_t ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0;
    std::uint16_t ds = 0, es = 0;
};

std::uint8_t lo(std::uint16_t r) { return static_cast<std::uint8_t>(r); }
std::uint8_t hi(std::uint16_t r) { return static_cast<std::uint8_t>(r >> 8); }
void set_lo(std::uint16_t& r, std::uint8_t v) { r = static_cast<std::uint16_t>((r & 0xFF00) | v); }
void set_hi(std::uint16_t& r, std::uint8_t v) { r = static_cast<std::uint16_t>((r & 0x00FF) | v << 8); }
std::uint16_t u16(int v) { return static_cast<std::uint16_t>(v); }
std::int16_t s16(std::uint16_t v) { return static_cast<std::int16_t>(v); }

// Near handlers of cursor_move_overlap (CS offsets).
enum : std::uint16_t {
    kOvSame = 0x13F5, kOvBelow = 0x1413, kOvAbove = 0x1444, kOvRightAbove = 0x14C1,
    kOvRightSame = 0x1491, kOvRightBelow = 0x14A4, kOvLeftBelow = 0x150D, kOvLeftSame = 0x14F9,
    kOvLeftAbove = 0x152B,
};

} // namespace

class Program::Input {
public:
    explicit Input(Program& x) : x_(x), cs_(core::ghidra_seg(x.lay_.input)), dseg_(x.ds.seg()) {}

    // ---- memory: DGROUP and code-segment offsets are written as in XP01 2819 and translated
    // for the running program (Program::in_ds/in_cs) ----
    std::uint16_t dw(std::uint16_t o) const { return x_.mem.u16(dseg_, x_.in_ds(o)); }
    std::uint8_t db(std::uint16_t o) const { return x_.mem.u8(dseg_, x_.in_ds(o)); }
    void sdw(std::uint16_t o, std::uint16_t v) { x_.mem.set16(dseg_, x_.in_ds(o), v); }
    void sdb(std::uint16_t o, std::uint8_t v) { x_.mem.set8(dseg_, x_.in_ds(o), v); }
    std::uint16_t cw(std::uint16_t o) const { return x_.mem.u16(cs_, x_.in_cs(o)); }
    std::uint8_t cb(std::uint16_t o) const { return x_.mem.u8(cs_, x_.in_cs(o)); }
    void scw(std::uint16_t o, std::uint16_t v) { x_.mem.set16(cs_, x_.in_cs(o), v); }
    void scb(std::uint16_t o, std::uint8_t v) { x_.mem.set8(cs_, x_.in_cs(o), v); }
    std::uint16_t code(std::uint16_t o) const { return x_.in_cs(o); } // stored near pointer
    std::uint16_t mw(std::uint16_t s, std::uint16_t o) const { return x_.mem.u16(s, o); }
    std::uint8_t mb(std::uint16_t s, std::uint16_t o) const { return x_.mem.u8(s, o); }
    void smb(std::uint16_t s, std::uint16_t o, std::uint8_t v) { x_.mem.set8(s, o, v); }
    void smw(std::uint16_t s, std::uint16_t o, std::uint16_t v) { x_.mem.set16(s, o, v); }
    FarPtr dptr(std::uint16_t o) const { return x_.mem.ptr(dseg_, x_.in_ds(o)); }

    // ---- 00C0 cursor_anim_reset ----
    void anim_reset()
    {
        std::uint16_t ax = dw(0x3BC);
        if (ax != 0x40) {
            sdw(0x3C6, ax);
            return;
        }
        sdw(0x474, 0);
        sdw(0x3C6, 0xFFFF);
        sdw(0x396, 0xFFFF);
        select_shape();
    }

    // ---- 00DB input_build_event ----
    void build_event()
    {
        std::uint16_t ax = dw(0x462);
        std::uint16_t old = dw(0x464);
        sdw(0x464, ax);
        if (old == 0)
            anim_reset();
        for (int i = 0; i < 8; i += 2)
            sdw(u16(0x19AC + i), dw(u16(0x486 + i)));
        FarPtr z = dptr(0x49A);
        x_.ds.set_ptr(x_.in_ds(0x19B8), z);
        std::uint16_t dx, cx;
        if (!z.null()) {
            dx = mw(z.seg, u16(z.off + 4));
            ax = dw(0x486);
            cx = dw(0x488);
            if (dx & 2) {
                ax = dw(0x48A);
                cx = dw(0x48C);
            }
            ax = u16(ax - mw(z.seg, u16(z.off + 8)));
            cx = u16(cx - mw(z.seg, u16(z.off + 0xA)));
            sdw(0x19B4, ax);
            sdw(0x19B6, cx);
            cx = mw(z.seg, u16(z.off + 0x10));
        } else {
            dx = 0;
            cx = 0;
            sdw(0x19B4, 0xFFFF);
            sdw(0x19B6, 0xFFFF);
        }
        std::uint8_t al = db(0x474);
        sdw(0x19AA, cx);
        if ((dx & 8) && (al & 0x0C)) {
            al &= 3;
        } else {
            sdw(0x474, dw(0x474) & 0x0303);
        }
        std::uint8_t ah = al;
        sdb(0x19A9, al & 3);
        std::uint8_t t = 0;
        auto rol2 = [](std::uint8_t v) { return static_cast<std::uint8_t>(v << 2 | v >> 6); };
        if ((dx & 8) && (ah & 0xC0)) {
            t = rol2(ah) & 3;
        } else if (ah & 0x30) {
            t = static_cast<std::uint8_t>(4 | (rol2(static_cast<std::uint8_t>(ah << 2)) & 3));
        } else if ((dx & 4) && (ah & 3)) {
            std::uint8_t r = static_cast<std::uint8_t>(ah >> 4 | ah << 4); // ror 4
            t = static_cast<std::uint8_t>(8 | (rol2(static_cast<std::uint8_t>(r << 2)) & 3));
        }
        sdw(0x19A6, t); // cbw of a value < 0x80
    }

    // ---- 01B0 input_get_event (keys and the key mapping table DS:1980/1984/1988) ----
    void get_event()
    {
        build_event();
        sdb(0x19A8, x_.mem.u8(0x40, 0x17) & 0x1F);
        std::uint16_t ev = dw(0x19A6);
        if (ev != 0 && (lo(ev) & 0xFC) != 8)
            return;
        std::uint16_t ax = key_next_event();
        if (ax == 0)
            return;
        sdw(0x19A6, 0xFFFF);
        std::uint16_t cx = dw(0x1988);
        if (cx) {
            FarPtr t = dptr(0x1980);
            std::uint16_t di = t.off;
            bool found = false;
            while (cx) {
                --cx;
                bool eq = mw(t.seg, di) == ax;
                di = u16(di + 2);
                if (eq) {
                    found = true;
                    break;
                }
            }
            if (found) {
                sdw(0x19A6, 0x0C);
                std::uint16_t idx = u16(di - (t.off + 2));
                FarPtr r = dptr(0x1984);
                ax = mw(r.seg, u16(r.off + idx));
            }
        }
        sdw(0x19AA, ax);
    }

    // ---- zones (list head DS:0496, far next pointer at +0) ----
    // 09E0 zone_find_prev: target dx:bx. Found: CF = 0, previous node cx:di, node es:si.
    bool find_prev(std::uint16_t dx, std::uint16_t bx, std::uint16_t& cx, std::uint16_t& di)
    {
        std::uint16_t es = dseg_, si = x_.in_ds(0x496);
        for (;;) {
            cx = mw(es, u16(si + 2));
            di = mw(es, si);
            if ((cx | di) == 0) {
                last_seg_ = es; // node with a NULL next (used by zone_append)
                last_off_ = si;
                return false;
            }
            std::uint16_t ax = es;
            es = cx;
            std::swap(di, si);
            if (cx == dx && si == bx) {
                cx = ax;
                return true;
            }
        }
    }
    // 0A07 zone_unlink: CF = 1 if not in the list.
    bool unlink(std::uint16_t dx, std::uint16_t bx)
    {
        std::uint16_t cx, di;
        if (!find_prev(dx, bx, cx, di))
            return false;
        std::uint16_t ax = mw(dx, u16(bx + 2));
        std::uint16_t si = mw(dx, bx);
        smw(cx, u16(di + 2), ax);
        smw(cx, di, si);
        return true;
    }
    // 0A23 (tail of zone_push_front)
    void push_front_link(std::uint16_t dx, std::uint16_t bx)
    {
        std::uint16_t old_off = dw(0x496), old_seg = dw(0x498);
        sdw(0x496, bx);
        sdw(0x498, dx);
        smw(dx, bx, old_off);
        smw(dx, u16(bx + 2), old_seg);
    }
    void push_front(std::uint16_t dx, std::uint16_t bx) // 0A20
    {
        unlink(dx, bx);
        push_front_link(dx, bx);
    }
    void append(std::uint16_t dx, std::uint16_t bx) // 0A35
    {
        std::uint16_t es, si;
        if (!unlink(dx, bx)) {
            es = last_seg_;
            si = last_off_;
        } else {
            es = dseg_;
            si = x_.in_ds(0x496);
            for (;;) {
                std::uint16_t ax = mw(es, u16(si + 2)), di = mw(es, si);
                if ((ax | di) == 0)
                    break;
                si = di;
                es = ax;
            }
        }
        smw(es, si, bx);
        smw(es, u16(si + 2), dx);
        smw(dx, bx, 0);
        smw(dx, u16(bx + 2), 0);
    }
    // 0A67: inserts zone dx:bx before node cx:di (not found: at the front).
    void insert_before(std::uint16_t dx, std::uint16_t bx, std::uint16_t ncx, std::uint16_t ndi)
    {
        unlink(dx, bx);
        std::uint16_t pcx, pdi;
        if (!find_prev(ncx, ndi, pcx, pdi)) {
            push_front_link(dx, bx);
            return;
        }
        smw(dx, bx, ndi);
        smw(dx, u16(bx + 2), ncx);
        smw(pcx, pdi, bx);
        smw(pcx, u16(pdi + 2), dx);
    }
    // 0A8E: inserts zone dx:bx after node cx:di.
    void insert_after(std::uint16_t dx, std::uint16_t bx, std::uint16_t cx, std::uint16_t di)
    {
        unlink(dx, bx);
        std::uint16_t ax = mw(cx, u16(di + 2));
        smw(cx, u16(di + 2), dx);
        std::uint16_t si = mw(cx, di);
        smw(cx, di, bx);
        smw(dx, u16(bx + 2), ax);
        smw(dx, bx, si);
    }

    // ---- cursor drawing ----
    // 0270 cursor_save_bg: toggles the background buffer (DS:0458 ^= 4) and saves the screen
    // under the current frame (DS:03CC) from A000:[0492] – unclipped.
    void save_bg() { save_bg_from(true, {0, 0xA000}); }
    // 03CA cursor_save_bg_from(dst, src) shares the copy; `toggle` = the near variant.
    void save_bg_from(bool toggle, FarPtr src, FarPtr dst = {})
    {
        if (toggle) {
            std::uint16_t bx = dw(0x458);
            set_lo(bx, lo(bx) ^ 4);
            sdb(0x458, lo(bx));
            dst = x_.mem.ptr(dseg_, x_.in_ds(u16(bx + 0x45A)));
        }
        FarPtr f = dptr(0x3CC);
        std::uint16_t w = mw(f.seg, f.off), h = mw(f.seg, u16(f.off + 2));
        std::uint16_t di = dst.off;
        smw(dst.seg, di, w);
        smw(dst.seg, u16(di + 2), h);
        smw(dst.seg, u16(di + 4), 0);
        smw(dst.seg, u16(di + 6), 0);
        di = u16(di + 8);
        std::uint16_t skip = u16(dw(0x39E) - w);
        std::uint16_t si = u16(src.off + dw(0x492));
        for (std::uint16_t r = h; r; --r) {
            for (std::uint16_t c = w; c; --c) {
                smb(dst.seg, di, mb(src.seg, si));
                di = u16(di + 1);
                si = u16(si + 1);
            }
            si = u16(si + skip);
        }
    }

    // 02B6 cursor_clip: image es:si at (cx, dx). CF = invisible. Otherwise ds:si = first
    // visible source byte, es:di = A000 position, bx = destination skip, dl/dh = visible
    // width/height, cx = source skip, ZF = (cx == 0).
    struct Clip {
        Regs r;
        bool cf = false, zf = false;
    };
    Clip clip(std::uint16_t es, std::uint16_t si, std::uint16_t cx, std::uint16_t dx)
    {
        Clip c;
        Regs& r = c.r;
        r.es = es;
        r.si = si;
        r.cx = cx;
        r.dx = dx;
        set_lo(r.bx, mb(es, si));
        set_hi(r.bx, mb(es, u16(si + 2)));
        if (s16(r.dx) < 0) {
            r.dx = u16(-r.dx);
            if (r.dx >= mw(es, u16(si + 2))) {
                c.cf = true;
                return c;
            }
            set_hi(r.bx, u16(hi(r.bx) - lo(r.dx)));
            r.ax = u16(lo(r.bx) * lo(r.dx));
            r.si = u16(r.si + r.ax);
            r.dx = 0;
        }
        r.si = u16(r.si + 8);
        r.ax = u16(hi(r.bx) + r.dx);
        {
            std::uint16_t h = dw(0x39C);
            bool borrow = r.ax < h;
            r.ax = u16(r.ax - h);
            if (!borrow) {
                if (hi(r.ax) != 0) {
                    c.cf = true;
                    return c;
                }
                std::uint8_t bh = hi(r.bx), al = lo(r.ax);
                std::uint8_t res = static_cast<std::uint8_t>(bh - al);
                set_hi(r.bx, res);
                if (!(bh > al)) { // "sub bh, al; ja": no borrow and not zero
                    c.cf = true;
                    return c;
                }
            }
        }
        r.ax = 0;
        if (s16(r.cx) < 0) {
            r.cx = u16(-r.cx);
            if (hi(r.cx) != 0) {
                c.cf = true;
                return c;
            }
            std::uint8_t bl = lo(r.bx), cl = lo(r.cx);
            set_lo(r.bx, static_cast<std::uint8_t>(bl - cl));
            if (bl <= cl) { // jbe
                c.cf = true;
                return c;
            }
            r.si = u16(r.si + r.cx);
            std::swap(r.cx, r.ax);
        }
        r.di = r.cx;
        {
            std::uint16_t w = dw(0x39A);
            if (r.cx >= w) {
                c.cf = true;
                return c;
            }
            r.cx = u16(r.cx - w);
        }
        r.cx = u16(r.cx + lo(r.bx)); // add cl, bl; adc ch, 0
        if (s16(r.cx) >= 0) {
            set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.cx)));
            r.ax = u16(r.ax + r.cx);
        }
        r.cx = r.ax;
        r.ax = u16(dw(0x39E) * r.dx); // mul dx (low word)
        r.di = u16(r.di + r.ax);
        r.di = u16(r.di + dw(0x3A6));
        r.dx = r.bx;
        r.bx = dw(0x39E);
        {
            std::uint8_t bl = lo(r.bx), dl = lo(r.dx);
            set_lo(r.bx, static_cast<std::uint8_t>(bl - dl));
            if (bl < dl)
                set_hi(r.bx, static_cast<std::uint8_t>(hi(r.bx) - 1));
        }
        r.ds = r.es;
        r.es = 0xA000;
        c.zf = r.cx == 0;
        return c;
    }

    // 034D… body of cursor_draw: transparent copy (colour 0 skipped), rows dh, width dl,
    // source skip cl (ch is the loop counter), destination skip bx.
    void draw_body(Regs r)
    {
        std::uint8_t dh = hi(r.dx);
        do {
            std::uint8_t ch = lo(r.dx);
            do {
                std::uint8_t v = mb(r.ds, r.si);
                r.si = u16(r.si + 1);
                if (v)
                    smb(r.es, r.di, v);
                r.di = u16(r.di + 1);
            } while (--ch);
            r.si = u16(r.si + lo(r.cx));
            r.di = u16(r.di + r.bx);
        } while (--dh);
    }
    // 038F… body of cursor_restore_bg: opaque copy; zf = source skip 0 (cx = dx path).
    void restore_body(Regs r, bool zf)
    {
        if (zf) {
            std::uint16_t ax = hi(r.dx);
            set_hi(r.dx, 0);
            do {
                for (std::uint16_t c = r.dx; c; --c) {
                    smb(r.es, r.di, mb(r.ds, r.si));
                    r.si = u16(r.si + 1);
                    r.di = u16(r.di + 1);
                }
                r.di = u16(r.di + r.bx);
            } while (--ax);
            return;
        }
        std::uint16_t ax = r.cx;
        std::uint8_t dh = hi(r.dx);
        do {
            set_lo(r.cx, lo(r.dx));
            for (std::uint16_t c = r.cx; c; --c) {
                smb(r.es, r.di, mb(r.ds, r.si));
                r.si = u16(r.si + 1);
                r.di = u16(r.di + 1);
            }
            set_lo(r.cx, 0);
            set_hi(r.cx, 0); // rep leaves cx = 0
            r.di = u16(r.di + r.bx);
            r.si = u16(r.si + ax);
        } while (--dh);
    }

    // 0338 cursor_draw
    void draw()
    {
        FarPtr f = dptr(0x3CC);
        Clip c = clip(f.seg, f.off, dw(0x48E), dw(0x490));
        if (c.cf)
            return;
        draw_body(c.r);
    }
    // 037F cursor_restore_bg(cx, dx): the other buffer (DS:0458 ^ 4) at (cx, dx).
    void restore_bg(std::uint16_t cx, std::uint16_t dx)
    {
        std::uint16_t bx = dw(0x458);
        set_lo(bx, lo(bx) ^ 4);
        FarPtr b = x_.mem.ptr(dseg_, x_.in_ds(u16(bx + 0x45A)));
        Clip c = clip(b.seg, b.off, cx, dx);
        if (c.cf)
            return;
        restore_body(c.r, c.zf);
    }
    // 03B8 cursor_restore_bg_cur: the current buffer at the current position.
    void restore_bg_cur()
    {
        FarPtr b = x_.mem.ptr(dseg_, x_.in_ds(u16(dw(0x458) + 0x45A)));
        Clip c = clip(b.seg, b.off, dw(0x48E), dw(0x490));
        if (c.cf)
            return;
        restore_body(c.r, c.zf);
    }
    // 0409 cursor_draw_to(img, dst): a background buffer (+4 = 0) is copied opaque, a frame
    // transparent; positions as on the screen plus the destination offset.
    void draw_to(FarPtr img, FarPtr dst)
    {
        std::uint16_t kind = mw(img.seg, u16(img.off + 4));
        Clip c = clip(img.seg, img.off, dw(0x48E), dw(0x490));
        if (c.cf)
            return;
        c.r.di = u16(c.r.di + dst.off);
        c.r.es = dst.seg;
        if (kind == 0)
            restore_body(c.r, c.zf);
        else
            draw_body(c.r);
    }

    // 12C3 cursor_move_overlap(cx, dx = old position): where the old and the new cursor
    // rectangles overlap, the new background buffer got the old cursor from the screen; the
    // overlap is taken from the old buffer instead, and the new frame is drawn into the old
    // buffer, so that restoring the old buffer afterwards leaves the new cursor intact.
    void move_overlap(std::uint16_t cx, std::uint16_t dx)
    {
        std::uint16_t ax = dw(0x48E);
        std::uint16_t si = 0;
        std::uint16_t bx;
        FarPtr di;
        auto buf = [&](std::uint16_t b) { return x_.mem.ptr(dseg_, x_.in_ds(u16(b + 0x45A))); };
        auto h_of = [&](FarPtr p) { return mw(p.seg, u16(p.off + 2)); };
        if (s16(cx) < s16(ax)) { // 12DE: old left of new
            bx = dw(0x458);
            set_lo(bx, lo(bx) ^ 4);
            di = buf(bx);
            ax = u16(ax - mw(di.seg, di.off));
            cx = u16(cx - ax);
            if (!(s16(cx) > 0))
                return;
            // 1329
            ax = dw(0x490);
            si = kOvLeftSame;
            if (s16(dx) > s16(ax)) { // 136B
                si = kOvLeftBelow;
                set_lo(bx, lo(bx) ^ 4);
                di = buf(bx);
                ax = u16(ax + h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) < 0))
                    return;
            } else if (dx != ax) {
                si = kOvLeftAbove;
                ax = u16(ax - h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) > 0))
                    return;
            }
        } else if (cx == ax) { // 12F1
            ax = dw(0x490);
            si = kOvSame;
            if (s16(dx) < s16(ax)) { // 1341
                si = kOvAbove;
                bx = dw(0x458);
                set_lo(bx, lo(bx) ^ 4);
                di = buf(bx);
                ax = u16(ax - h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) > 0))
                    return;
            } else if (dx != ax) {
                si = kOvBelow;
                bx = dw(0x458);
                di = buf(bx);
                ax = u16(ax + h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) < 0))
                    return;
            }
        } else { // old right of new
            bx = dw(0x458);
            di = buf(bx);
            ax = u16(ax + mw(di.seg, di.off));
            cx = u16(cx - ax);
            if (!(s16(cx) < 0))
                return;
            // 1311
            ax = dw(0x490);
            si = kOvRightSame;
            if (s16(dx) < s16(ax)) { // 1358
                si = kOvRightAbove;
                set_lo(bx, lo(bx) ^ 4);
                di = buf(bx);
                ax = u16(ax - h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) > 0))
                    return;
            } else if (dx != ax) {
                si = kOvRightBelow;
                ax = u16(ax + h_of(di));
                dx = u16(dx - ax);
                if (!(s16(dx) < 0))
                    return;
            }
        }
        // 137E
        Regs r;
        r.ax = si;
        r.cx = cx;
        r.dx = dx;
        bx = dw(0x458);
        FarPtr cur = buf(bx);
        set_lo(bx, lo(bx) ^ 4);
        FarPtr old = buf(bx);
        r.es = cur.seg;
        r.di = cur.off;
        r.ds = old.seg;
        r.si = old.off;
        r.bx = bx;
        const std::uint16_t cur_off = r.di;
        overlap_geometry(r, si);
        if (lo(r.dx) == 0 || hi(r.dx) == 0)
            return;
        r.si = u16(r.si + 8);
        r.di = u16(r.di + 8);
        std::uint16_t rel = u16(r.di - cur_off);
        const std::uint16_t old_seg = r.ds, old_pos = r.si;
        const std::uint16_t dxs = r.dx;
        // old background → new background
        std::uint8_t dh = hi(r.dx);
        do {
            for (std::uint16_t c = lo(r.dx); c; --c) {
                smb(r.es, r.di, mb(r.ds, r.si));
                r.si = u16(r.si + 1);
                r.di = u16(r.di + 1);
            }
            r.si = u16(r.si + r.ax);
            r.di = u16(r.di + r.bx);
        } while (--dh);
        // new frame → old background (transparent)
        r.dx = dxs;
        r.di = old_pos;
        r.es = old_seg;
        FarPtr f = dptr(0x3CC);
        r.ds = f.seg;
        r.si = u16(f.off + rel);
        std::uint8_t skip = lo(r.ax);
        dh = hi(r.dx);
        do {
            std::uint8_t ch = lo(r.dx);
            do {
                std::uint8_t v = mb(r.ds, r.si);
                r.si = u16(r.si + 1);
                if (v)
                    smb(r.es, r.di, v);
                r.di = u16(r.di + 1);
            } while (--ch);
            r.si = u16(r.si + r.bx);
            r.di = u16(r.di + skip);
        } while (--dh);
    }

    // Handlers 13F5…152B: es:di = new buffer, ds:si = old buffer, cx/dx = distances from
    // the dispatch. Out: si/di at the overlap, dl/dh = width/height, ax = old-buffer skip,
    // bx = new-buffer skip.
    void overlap_geometry(Regs& r, std::uint16_t h)
    {
        auto ESb = [&](int o) { return mb(r.es, u16(r.di + o)); };
        auto ESw = [&](int o) { return mw(r.es, u16(r.di + o)); };
        auto DSb = [&](int o) { return mb(r.ds, u16(r.si + o)); };
        auto DSw = [&](int o) { return mw(r.ds, u16(r.si + o)); };
        auto xchg_bh_al = [&] {
            std::uint8_t t = hi(r.bx);
            set_hi(r.bx, lo(r.ax));
            set_lo(r.ax, t);
        };
        switch (h) {
        case kOvSame: { // 13F5
            set_hi(r.dx, ESb(2));
            if (!(hi(r.dx) < DSb(2)))
                set_hi(r.dx, DSb(2));
            r.ax = DSw(0);
            r.bx = ESw(0);
            set_lo(r.dx, lo(r.ax));
            if (!(r.ax < r.bx))
                set_lo(r.dx, lo(r.bx));
            set_lo(r.ax, static_cast<std::uint8_t>(lo(r.ax) - lo(r.dx)));
            set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.dx)));
            return;
        }
        case kOvBelow: { // 1413
            r.dx = u16(-r.dx);
            r.ax = ESw(0);
            r.cx = ESw(2);
            r.cx = u16(r.cx - r.dx);
            set_hi(r.dx, lo(r.ax));
            { std::uint8_t t = hi(r.dx); set_hi(r.dx, lo(r.dx)); set_lo(r.dx, t); }
            r.ax = u16(lo(r.ax) * lo(r.cx));
            r.di = u16(r.di + r.ax);
            set_lo(r.cx, DSb(0));
            set_hi(r.cx, DSb(2));
            r.ax = 0;
            r.bx = 0;
            set_lo(r.ax, lo(r.cx));
            set_lo(r.bx, lo(r.dx));
            if (lo(r.cx) < lo(r.dx))
                std::swap(r.dx, r.cx);
            if (hi(r.cx) < hi(r.dx)) {
                std::uint8_t t = hi(r.cx);
                set_hi(r.cx, hi(r.dx));
                set_hi(r.dx, t);
            }
            set_lo(r.ax, static_cast<std::uint8_t>(lo(r.ax) - lo(r.dx)));
            set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.dx)));
            return;
        }
        case kOvAbove: { // 1444
            r.ax = DSw(0);
            r.cx = DSw(2);
            r.cx = u16(r.cx - r.dx);
            set_hi(r.dx, lo(r.ax));
            { std::uint8_t t = hi(r.dx); set_hi(r.dx, lo(r.dx)); set_lo(r.dx, t); }
            r.ax = u16(lo(r.ax) * lo(r.cx));
            r.si = u16(r.si + r.ax);
            r.bx = ESw(0);
            r.ax = 0;
            set_lo(r.ax, lo(r.dx));
            set_lo(r.cx, lo(r.bx));
            set_hi(r.cx, ESb(2));
            if (lo(r.cx) < lo(r.dx))
                std::swap(r.dx, r.cx);
            if (hi(r.cx) < hi(r.dx)) {
                std::uint8_t t = hi(r.cx);
                set_hi(r.cx, hi(r.dx));
                set_hi(r.dx, t);
            }
            set_lo(r.ax, static_cast<std::uint8_t>(lo(r.ax) - lo(r.dx)));
            set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.dx)));
            return;
        }
        case kOvRightSame: // 1491
            ov1471(r);
            set_hi(r.dx, DSb(2));
            if (!(hi(r.cx) < hi(r.dx)))
                set_hi(r.cx, hi(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        case kOvRightBelow: { // 14A4
            ov1471(r);
            r.dx = u16(-r.dx);
            set_hi(r.cx, static_cast<std::uint8_t>(hi(r.cx) - lo(r.dx)));
            r.ax = u16(lo(r.ax) * hi(r.cx));
            r.di = u16(r.di + r.ax);
            set_hi(r.cx, lo(r.dx));
            set_hi(r.dx, DSb(2));
            if (!(hi(r.cx) < hi(r.dx)))
                set_hi(r.cx, hi(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        }
        case kOvRightAbove: { // 14C1
            ov1471(r);
            set_hi(r.dx, DSb(2));
            set_hi(r.dx, static_cast<std::uint8_t>(hi(r.dx) - lo(r.dx)));
            set_lo(r.ax, hi(r.ax));
            r.ax = u16(lo(r.ax) * hi(r.dx));
            r.si = u16(r.si + r.ax);
            if (!(hi(r.cx) < lo(r.dx)))
                set_hi(r.cx, lo(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        }
        case kOvLeftSame: // 14F9
            ov14dc(r);
            set_hi(r.dx, ESb(2));
            if (!(hi(r.cx) < hi(r.dx)))
                set_hi(r.cx, hi(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        case kOvLeftBelow: { // 150D
            ov14dc(r);
            r.dx = u16(-r.dx);
            set_hi(r.dx, lo(r.dx));
            set_hi(r.ax, ESb(2));
            set_hi(r.ax, static_cast<std::uint8_t>(hi(r.ax) - hi(r.dx)));
            r.ax = u16(lo(r.ax) * hi(r.ax));
            r.di = u16(r.di + r.ax);
            if (!(hi(r.cx) < hi(r.dx)))
                set_hi(r.cx, hi(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        }
        case kOvLeftAbove: { // 152B
            ov14dc(r);
            set_lo(r.ax, static_cast<std::uint8_t>(hi(r.cx) - lo(r.dx)));
            r.ax = u16(lo(r.ax) * hi(r.ax));
            r.si = u16(r.si + r.ax);
            set_hi(r.cx, ESb(2));
            if (!(hi(r.cx) < lo(r.dx)))
                set_hi(r.cx, lo(r.dx));
            std::swap(r.cx, r.dx);
            r.ax = 0;
            xchg_bh_al();
            return;
        }
        default:
            throw std::logic_error("cursor_move_overlap: unknown handler");
        }
    }
    // 1471: old cursor right of the new one (cx < 0 = horizontal overlap).
    void ov1471(Regs& r)
    {
        r.cx = u16(-r.cx);
        set_lo(r.bx, mb(r.es, r.di));
        set_hi(r.cx, mb(r.es, u16(r.di + 2)));
        r.ax = 0;
        set_lo(r.ax, lo(r.bx));
        set_lo(r.ax, static_cast<std::uint8_t>(lo(r.ax) - lo(r.cx)));
        r.di = u16(r.di + r.ax);
        set_hi(r.bx, mb(r.ds, r.si));
        if (hi(r.bx) < lo(r.cx))
            set_lo(r.cx, hi(r.bx));
        r.ax = r.bx;
        set_hi(r.bx, static_cast<std::uint8_t>(hi(r.bx) - lo(r.cx)));
        set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.cx)));
    }
    // 14DC: old cursor left of the new one.
    void ov14dc(Regs& r)
    {
        set_lo(r.bx, mb(r.es, r.di));
        set_hi(r.cx, mb(r.ds, u16(r.si + 2)));
        r.ax = 0;
        set_lo(r.ax, mb(r.ds, r.si));
        set_hi(r.bx, lo(r.ax));
        set_lo(r.ax, static_cast<std::uint8_t>(lo(r.ax) - lo(r.cx)));
        r.si = u16(r.si + r.ax);
        if (lo(r.bx) < lo(r.cx))
            set_lo(r.cx, lo(r.bx));
        r.ax = r.bx;
        set_hi(r.bx, static_cast<std::uint8_t>(hi(r.bx) - lo(r.cx)));
        set_lo(r.bx, static_cast<std::uint8_t>(lo(r.bx) - lo(r.cx)));
    }

    // ---- shapes and animation ----
    // 11F8 cursor_select_shape: request DS:03C6 (−1 = keep; 40h = the built-in wait shape,
    // which defers other requests into DS:03C8); shapes < 80h are built in (DS:03D4 + n),
    // others are game shapes at [DS:0454] + n − 80h.
    void select_shape()
    {
        std::uint16_t bx = dw(0x3C6);
        std::uint16_t ax = dw(0x3BC);
        std::uint16_t es = dseg_;
        bool game = false;
        if (ax == 0x40) {
            if (bx == 0x40)
                return;
            if (s16(bx) >= 0) {
                sdw(0x3C8, bx);
                sdw(0x3C6, ax);
                return;
            }
            bx = dw(0x3C8);
            sdw(0x3C6, bx);
            sdw(0x3BC, bx);
            game = bx >= 0x80;
        } else {
            if (s16(bx) < 0) {
                sdw(0x3C6, ax);
                return;
            }
            sdw(0x3BC, bx);
            if (bx != 0x40) {
                sdw(0x3C8, bx);
                game = bx >= 0x80;
            }
        }
        if (game) {
            FarPtr g = dptr(0x454);
            es = g.seg;
            bx = u16(g.off + bx - 0x80);
        } else {
            es = dseg_;
            bx = u16(bx + x_.in_ds(0x3D4));
        }
        sdw(0x3D0, bx);
        sdw(0x3D2, es);
        ax = mw(es, u16(bx + 8));
        sdw(0x3BE, ax);
        if (!(ax & 0x80))
            sdw(0x3CA, dw(0x3BC));
        ax = u16(mw(es, u16(bx + 0xA)) << 2);
        FarPtr frames = x_.mem.ptr(es, bx);
        FarPtr f = x_.mem.ptr(frames.seg, u16(frames.off + ax));
        x_.ds.set_ptr(x_.in_ds(0x3CC), f);
        sdw(0x3C0, 0);
        sdw(0x3C2, 0);
        sdw(0x3C4, 0);
    }

    // Duration functions (table CS:1176), shape es:bx, frame ax.
    std::uint16_t duration(std::uint16_t fn, std::uint16_t es, std::uint16_t bx, std::uint16_t ax)
    {
        switch (fn) {
        case 0: // 117E
            return mw(es, u16(bx + 0xC));
        case 1: // 1183
            return ax ? mw(es, u16(bx + 0xC)) : mw(es, u16(bx + 0x10));
        case 2: // 118C
            if (s16(u16(ax - 1)) < 0)
                return mw(es, u16(bx + 0xC));
            return mb(es, u16(bx + ax - 1 + 0x10));
        default: { // 1198 cursor_anim_random
            std::uint16_t d = rand_step();
            std::uint16_t n = mw(es, u16(bx + 0x10));
            if (n == 0)
                throw std::logic_error("cursor_anim_random: division by zero (UNVERIFIED path)");
            return u16(d % n + mw(es, u16(bx + 0xC)));
        }
        }
    }
    // s = lo(0x3E5·s) + 0x3F1 + hi(0x3E5·s) + carry (DS:19BC)
    std::uint16_t rand_step()
    {
        std::uint32_t p = 0x3E5u * dw(0x19BC);
        std::uint32_t lo16 = (p & 0xFFFF) + 0x3F1;
        std::uint16_t v = u16(static_cast<int>(lo16 + (p >> 16) + (lo16 >> 16)));
        sdw(0x19BC, v);
        return v;
    }
    // Frame functions (table CS:11B7): frame index → image index.
    std::uint16_t frame_fn(std::uint16_t fn, std::uint16_t es, std::uint16_t bx, std::uint16_t ax)
    {
        std::uint16_t n = mw(es, u16(bx + 0xE));
        switch (fn) {
        case 0: // 11F0
            return ax;
        case 1: // 11F1: backwards
            return u16(~u16(ax - n));
        case 2: // 11BF: there and back
            if (ax <= (n >> 1))
                return ax;
            return u16(n - ax);
        default: { // 11CF: random walk – odd parity of the new low byte steps back by two
            std::uint16_t v = rand_step();
            std::uint8_t l = lo(v);
            int bits = 0;
            for (int i = 0; i < 8; ++i)
                bits += (l >> i) & 1;
            if ((bits & 1) == 0) // jp: even parity keeps the frame
                return ax;
            ax = u16(ax - 2);
            if (s16(ax) < 0)
                ax = u16(n - 1);
            sdw(0x3C4, ax);
            return ax;
        }
        }
    }

    // 0E9B input_zones_and_anim: idle timer (wait shape), zone hit test (only when si & 3:
    // the position changed), button state machine, cursor animation; in: si = redraw flags.
    // Returns the flags (also DS:0396).
    std::uint16_t zones_and_anim(std::uint16_t si)
    {
        std::uint16_t ax = dw(0x3BA);
        {
            std::uint16_t c = dw(0x464);
            if (c < ax) {
                sdw(0x464, 0);
                if (dw(0x3BC) != 0x40) {
                    sdw(0x3C6, 0x40);
                    sdw(0x474, 0);
                    if (dw(0x41C) & 0x20) {
                        select_shape();
                        si |= 4;
                        ax = dw(0x3BA);
                    }
                }
            } else {
                sdw(0x464, u16(c - ax));
            }
        }
        if (si & 3) {
            sdw(0x396, si);
            const std::uint16_t cx = dw(0x486);
            const std::uint16_t hx = u16(cx + dw(0x3A2));
            const std::uint16_t dx = dw(0x488);
            FarPtr z = dptr(0x496);
            bool hit = false;
            while (!z.null()) {
                std::uint16_t fl = mw(z.seg, u16(z.off + 4));
                std::uint16_t zx = mw(z.seg, u16(z.off + 8)), zw = mw(z.seg, u16(z.off + 0xC));
                std::uint16_t zy = mw(z.seg, u16(z.off + 0xA)), zh = mw(z.seg, u16(z.off + 0xE));
                if (fl & 1) {
                    if (!(fl & 2)) {
                        hit = !(zx > cx) && !(u16(zx + zw) <= cx) && !(zy > dx) && !(u16(zy + zh) <= dx);
                    } else { // hotspot-relative: the additions must carry
                        hit = !(zx < hx) && (zx + zw > 0xFFFF) && !(zy < dx) && (zy + zh > 0xFFFF);
                    }
                }
                if (hit)
                    break;
                z = x_.mem.ptr(z.seg, z.off);
            }
            bool to_fcc = false;
            if (hit) {
                FarPtr prev = dptr(0x49A);
                if (z == prev) {
                    to_fcc = true;
                } else {
                    x_.ds.set_ptr(x_.in_ds(0x49A), z);
                    std::uint16_t sh = mw(z.seg, u16(z.off + 6));
                    bool use = true;
                    if (sh == 0) {
                        use = false;
                    } else if (hi(sh) != 0) {
                        if (db(0x475) & 3)
                            set_lo(sh, hi(sh));
                        else if (lo(sh) == 0)
                            use = false;
                    }
                    if (use) {
                        std::uint16_t a = u16((lo(sh) - 1) << 5);
                        FarPtr g = dptr(0x454);
                        std::uint16_t bx = u16(g.off + a);
                        sdw(0x3C6, u16(a + 0x80));
                        if (mw(g.seg, u16(bx + 8)) & 0x20) {
                            select_shape();
                            sdb(0x396, db(0x396) | 4);
                        }
                        to_fcc = true;
                    }
                }
            } else {
                x_.ds.set_ptr(x_.in_ds(0x49A), {});
            }
            if (!to_fcc && dw(0x3BC) >= 0x80) { // 0FAE
                sdw(0x3C6, 0);
                if (dw(0x3DC) & 0x20) {
                    select_shape();
                    sdb(0x396, db(0x396) | 4);
                }
            }
            ax = dw(0x3BA); // 0FCC
            si = dw(0x396);
        }
        // 0FD3: buttons
        std::uint16_t cx = dw(0x474);
        {
            std::uint16_t dx = cx & 0x0303;
            std::uint8_t dh = static_cast<std::uint8_t>(hi(dx) ^ lo(dx));
            std::uint8_t cl = lo(cx), ch = hi(cx);
            if (!(ch & dh)) {
                if (cl & 0x0C) {
                    std::uint16_t t = dw(0x476);
                    sdw(0x476, u16(t - ax));
                    if (t < ax)
                        cl &= 0xF0;
                }
            } else {
                dh &= ch;
                dh = static_cast<std::uint8_t>(dh << 2);
                if (dh & cl) {
                    dh = static_cast<std::uint8_t>(dh << 4);
                    cl |= dh;
                    cl &= 0xF3;
                } else {
                    cl |= dh;
                    dh = static_cast<std::uint8_t>(dh << 2);
                    cl |= dh;
                    sdw(0x476, dw(0x472));
                    FarPtr z = dptr(0x49A);
                    if (!z.null()) {
                        std::uint8_t zh = mb(z.seg, u16(z.off + 7));
                        if (zh) {
                            std::uint16_t d = u16((zh - 1) << 5);
                            FarPtr g = dptr(0x454);
                            std::uint16_t bx = u16(g.off + d);
                            sdw(0x3C6, u16(d + 0x80));
                            if (mw(g.seg, u16(bx + 8)) & 0x20) {
                                select_shape();
                                si |= 4;
                                ax = dw(0x3BA);
                            }
                        }
                    }
                }
            }
            cl &= 0xFC;
            cl |= ch;
            ch = db(0x46E);
            sdw(0x474, u16(cl | ch << 8));
        }
        (void)ax;
        // 1066: animation
        cx = dw(0x3BE);
        ax = dw(0x3BA);
        enum { kStart, kAdvance, kShow, kDone } st;
        if (cx & 0x100) {
            st = dw(0x3BC) == dw(0x3C6) ? kDone : kStart;
        } else {
            std::uint16_t t = dw(0x3C0);
            sdw(0x3C0, u16(t - ax));
            st = t < ax ? kAdvance : kDone;
        }
        std::uint16_t fnf = 0;
        FarPtr shp{};
        for (;;) {
            if (st == kStart) { // 107F
                si |= 4;
                select_shape();
                cx = dw(0x3BE);
                fnf = cx & 3;
                shp = dptr(0x3D0);
                sdw(0x3C0, duration((cx & 0xC) >> 2, shp.seg, shp.off, 0));
                st = kShow;
            } else if (st == kAdvance) { // 10B2
                fnf = cx & 3;
                shp = dptr(0x3D0);
                for (;;) {
                    ax = u16(dw(0x3C4) + 1);
                    if (!(ax < mw(shp.seg, u16(shp.off + 0xE)))) {
                        if (dw(0x3C6) != dw(0x3BC)) {
                            st = kStart;
                            break;
                        }
                        ax = 0;
                        if (cx & 0x10) { // 1120: stop at the end
                            sdw(0x3C4, ax);
                            cx |= 0x100;
                            sdw(0x3BE, cx);
                            if (cx & 0x80) { // 1117
                                sdw(0x3C6, dw(0x3CA));
                                st = kStart;
                            } else {
                                st = (cx & 0x200) ? kShow : kDone;
                            }
                            break;
                        }
                    }
                    sdw(0x3C4, ax);
                    std::uint16_t d = duration((cx & 0xC) >> 2, shp.seg, shp.off, ax);
                    std::uint16_t t = dw(0x3C0);
                    sdw(0x3C0, u16(t + d));
                    if (t + d > 0xFFFF) {
                        st = kShow;
                        break;
                    }
                }
                if (st == kStart)
                    continue;
            }
            if (st == kShow) { // 10F2
                ax = frame_fn(fnf, shp.seg, shp.off, dw(0x3C4));
                sdw(0x3C2, ax);
                ax = u16(ax + mw(shp.seg, u16(shp.off + 0xA)));
                FarPtr frames = x_.mem.ptr(shp.seg, shp.off);
                x_.ds.set_ptr(x_.in_ds(0x3CC), x_.mem.ptr(frames.seg, u16(frames.off + (ax << 2))));
                si |= 4;
            }
            break;
        }
        // 1137
        sdw(0x396, si);
        if (si == 0)
            return si;
        FarPtr s = dptr(0x3D0);
        std::uint16_t x0 = u16(mw(s.seg, u16(s.off + 4)) + dw(0x486));
        sdw(0x48E, x0);
        std::uint16_t y0 = u16(mw(s.seg, u16(s.off + 6)) + dw(0x488));
        sdw(0x490, y0);
        std::int32_t lin = static_cast<std::int32_t>(s16(y0)) * s16(dw(0x39E));
        std::uint32_t v = static_cast<std::uint32_t>(lin) + (static_cast<std::uint32_t>(dw(0x3A8)) << 16 | dw(0x3A6));
        v += static_cast<std::uint32_t>(static_cast<std::int32_t>(s16(x0)));
        sdw(0x492, u16(static_cast<int>(v & 0xFFFF)));
        sdw(0x494, u16(static_cast<int>(v >> 16)));
        return si;
    }

    // 0D79 mouse_read_accel: INT 33h mickeys and buttons, acceleration, divisor, bounds.
    std::uint16_t read_accel()
    {
        near_hook(dw(0x49E));
        near_hook(dw(0x4A0));
        if (dw(0x394)) {
            auto [mx, my] = x_.mouse_read_mickeys(); // INT 33h/0Bh
            sdw(0x482, u16(dw(0x482) + mx));
            sdw(0x484, u16(dw(0x484) + my));
            sdb(0x475, db(0x475) | lo(x_.mouse_buttons())); // INT 33h/05h, BX = 0
        }
        auto accel = [&](std::uint16_t v, std::uint16_t fvar, std::uint16_t dvar) {
            std::uint16_t a = s16(v) < 0 ? u16(-v) : v;
            std::uint32_t p = static_cast<std::uint32_t>(a) * dw(0x478);
            std::uint32_t sum = (p & 0xFFFF) + (dw(fvar) >> 1);
            std::uint16_t hi16 = u16(static_cast<int>((p >> 16) * 2 + (sum >> 16)));
            std::uint16_t f = u16(static_cast<int>(sum & 0xFFFF));
            if (hi16 != 0 || f >= 0x1000)
                f = 0x1000;
            sdw(fvar, f);
            if (hi(f) != 0) {
                std::int32_t q = static_cast<std::int32_t>(s16(f)) * s16(dw(dvar));
                std::uint32_t uq = static_cast<std::uint32_t>(q);
                std::uint16_t r = u16(static_cast<int>(((uq >> 8) & 0xFFFF) + ((uq >> 7) & 1)));
                sdw(dvar, r);
                return true;
            }
            return false;
        };
        std::uint16_t bx = dw(0x482);
        accel(dw(0x484), 0x480, 0x484);
        if (accel(bx, 0x47E, 0x482))
            bx = dw(0x482);
        std::uint16_t si = dw(0x396);
        auto axis = [&](std::uint16_t val, std::uint16_t remvar, std::uint16_t divvar, std::uint16_t posvar,
                        std::uint16_t minvar, std::uint16_t maxvar, std::uint16_t bit) {
            std::int16_t div = s16(dw(divvar));
            if (div == 0)
                throw std::logic_error("mouse_read_accel: division by zero");
            std::int16_t q = static_cast<std::int16_t>(s16(val) / div);
            std::int16_t r = static_cast<std::int16_t>(s16(val) % div);
            sdw(remvar, u16(r));
            if (q != 0) {
                sdw(remvar, 0);
                std::uint16_t old = dw(posvar);
                std::int16_t p = static_cast<std::int16_t>(q + s16(old));
                std::int16_t mn = s16(dw(minvar)), mx = s16(dw(maxvar));
                if (p < mn)
                    p = mn;
                else if (p > mx)
                    p = mx;
                if (u16(p) != old) {
                    sdw(posvar, u16(p));
                    si |= bit;
                }
            }
        };
        axis(dw(0x484), 0x484, 0x47C, 0x488, 0x3AC, 0x3B0, 2);
        sdw(0x48C, u16(dw(0x488) + dw(0x3A4)));
        axis(bx, 0x482, 0x47A, 0x486, 0x3AA, 0x3AE, 1);
        sdw(0x48A, u16(dw(0x486) + dw(0x3A2)));
        sdw(0x396, si);
        return si;
    }

    // Near hooks DS:049E/04A0: 0D0E (ret) or 05C2 (kbd_cursor_keys).
    void near_hook(std::uint16_t addr)
    {
        if (addr == code(0x0D0E))
            return;
        if (addr == code(0x05C2)) {
            cursor_keys();
            return;
        }
        throw std::logic_error("2819: unknown near hook");
    }

    // 05C2 kbd_cursor_keys: game keys 1..8 move the cursor (accelerating per direction,
    // DS:198C), 9/10 are the buttons, 11/12 select the speed.
    void cursor_keys()
    {
        if (cb(0x4C2) == 0) {
            sdw(0x46E, 0);
            return;
        }
        std::uint16_t cx = dw(0x3BA);
        if (cx == 0)
            return;
        auto fill = [&](std::uint16_t v) {
            for (int i = 0; i < 8; ++i)
                sdw(u16(0x198C + 2 * i), v);
        };
        if (cb(0x460))
            fill(dw(0x468));
        else if (cb(0x461))
            fill(dw(0x46A));
        else {
            std::uint16_t ax = dw(0x468), bx = dw(0x46C), dx = dw(0x46A);
            for (int i = 0; i < 8; ++i) {
                std::uint16_t o = u16(0x198C + 2 * i);
                if (cb(u16(0x456 + i)) == 0) {
                    sdw(o, ax);
                } else {
                    sdw(o, u16(dw(o) + bx));
                    if (dw(o) > dx)
                        sdw(o, dx);
                }
            }
        }
        cx = dw(0x3BA);
        if (cx > 10)
            cx = 10;
        const bool single = lo(cx) == 1;
        int k = 0;
        auto step = [&]() -> std::uint16_t {
            std::uint8_t key = cb(u16(0x456 + k));
            std::uint16_t speed = dw(u16(0x198C + 2 * k));
            ++k;
            if (key == 0) // cbw of a 0/1 state
                return 0;
            if (single)
                return speed >> 8;
            std::uint32_t p = static_cast<std::uint32_t>(cx) * speed;
            return u16(static_cast<int>((p >> 8) & 0xFFFF));
        };
        auto add = [&](std::uint16_t o, int sign, std::uint16_t v) { sdw(o, u16(dw(o) + sign * v)); };
        std::uint16_t v;
        v = step(); add(0x482, -1, v); add(0x484, -1, v);
        v = step(); add(0x484, -1, v);
        v = step(); add(0x482, 1, v); add(0x484, -1, v);
        v = step(); add(0x482, -1, v);
        v = step(); add(0x482, 1, v);
        v = step(); add(0x482, -1, v); add(0x484, 1, v);
        v = step(); add(0x484, 1, v);
        v = step(); add(0x482, 1, v); add(0x484, 1, v);
        sdb(0x46E, static_cast<std::uint8_t>(cb(0x45E) | cb(0x45F) << 1));
    }

    // 1547 input_reset
    void reset()
    {
        std::uint16_t old = dw(0x464);
        sdw(0x464, dw(0x462));
        if (old == 0) {
            std::uint16_t ax = dw(0x3BC);
            if (ax != 0x40) {
                sdw(0x3C6, ax);
            } else {
                sdw(0x3C6, 0xFFFF);
                sdw(0x396, 0xFFFF);
                select_shape();
            }
        }
        sdw(0x396, 0xFFFF);
        sdw(0x3B8, 0);
        sdw(0x466, 0);
        sdw(0x3BA, 0);
        near_hook(dw(0x49E));
        near_hook(dw(0x4A0));
        sdw(0x482, 0);
        sdw(0x484, 0);
        sdw(0x47E, 0);
        sdw(0x480, 0);
        std::uint8_t al = 0;
        if (dw(0x394)) {
            x_.mouse_read_mickeys();
            al = lo(x_.mouse_buttons());
        }
        al |= db(0x46E);
        sdw(0x474, u16(al | al << 8));
    }

    // 0D32 input_tick; `zf` = the caller's flags (the routine branches on them).
    void tick(bool zf)
    {
        std::uint16_t ax = dw(0x3B8);
        sdw(0x3B8, 0);
        sdw(0x3BA, ax);
        if (zf) {
            read_accel();
            zones_and_anim(dw(0x396));
            sdw(0x3BA, 0);
            return;
        }
        std::uint16_t ox = dw(0x48E), oy = dw(0x490);
        std::uint16_t si = read_accel();
        si = zones_and_anim(si);
        if (si == 0)
            return;
        save_bg();
        move_overlap(ox, oy);
        draw();
        restore_bg(ox, oy);
        sdw(0x396, 0);
        sdw(0x3BA, 0);
    }

    // ---- keyboard ----
    void buffered_install() // 07A1
    {
        call_199c();
        sdw(0x199C, code(0x07BF));
        scw(0x454, code(0x0720));
    }
    void call_199c()
    {
        std::uint16_t h = dw(0x199C);
        if (h == code(0x07BF)) {
            scw(0x710, 0);
            scw(0x712, 0);
        } else if (h != code(0x0543)) {
            throw std::logic_error("2819: unknown hook DS:199C");
        }
    }
    void buffered_flush() // 07B3
    {
        if (cw(0x454) != code(0x0720))
            buffered_install();
        scw(0x710, 0);
        scw(0x712, 0);
    }
    std::uint16_t peek_near() // 07CA
    {
        if (cw(0x454) != code(0x0720))
            buffered_install();
        if (x_.replay) // frame comparison: the original's keys (tag 0Ah, framereplay.h)
            return x_.replay->key_peek();
        std::uint16_t bx = cw(0x710);
        if (cw(0x712) == bx)
            return 0;
        return cw(u16(0x6D0 + bx));
    }
    std::uint16_t get_near() // 0818
    {
        if (cw(0x454) != code(0x0720))
            buffered_install();
        if (x_.replay) // frame comparison: the original's keys (tag 0Ah, framereplay.h)
            return x_.replay->key_get();
        std::uint16_t bx = cw(0x710);
        if (cw(0x712) == bx)
            return 0;
        std::uint16_t ax = cw(u16(0x6D0 + bx));
        bx = u16(bx + 2);
        set_lo(bx, lo(bx) & 0x3E);
        scw(0x710, bx);
        return ax;
    }
    std::uint16_t key_next_event() // 0891
    {
        std::uint16_t ax = get_near();
        return ax ? translate(ax) : 0;
    }
    std::uint16_t key_peek_event() // 0899
    {
        std::uint16_t ax = peek_near();
        return ax ? translate(ax) : 0;
    }

    // 08A1 key_translate: BIOS key word → (class AH, code AL).
    std::uint16_t translate(std::uint16_t ax)
    {
        std::uint16_t cx = dw(0x19A0);
        if (cx) {
            FarPtr t = dptr(0x19A2);
            if (!t.null()) {
                std::uint16_t di = t.off;
                while (cx) {
                    --cx;
                    bool eq = mw(t.seg, di) == ax;
                    di = u16(di + 2);
                    if (eq) {
                        std::uint16_t idx = u16((di - (t.off + 2)) >> 1);
                        set_hi(idx, static_cast<std::uint8_t>(hi(idx) + 0x0B));
                        return idx;
                    }
                }
            }
        }
        std::uint8_t al = lo(ax), ah = hi(ax);
        auto scan_cs = [&](std::uint16_t table, std::uint16_t n, std::uint8_t v, bool& found) {
            std::uint16_t di = table;
            found = false;
            while (n) {
                --n;
                bool eq = cb(di) == v;
                di = u16(di + 1);
                if (eq) {
                    found = true;
                    break;
                }
            }
            return u16(di - (table + 1));
        };
        if (al == 0) { // 092C: extended key
            std::uint8_t sc = ah;
            if (sc == 0x0F)
                return 0x0106;
            if (sc == 0x52)
                return 0x0107;
            if (sc == 0x53)
                return 0x0108;
            if (sc == 0x72)
                return 0x090C;
            if (sc >= 0x3B && sc < 0x45)
                return u16(0x0300 | (sc - 0x3A));
            if (sc >= 0x54 && sc < 0x72) {
                std::uint8_t v = static_cast<std::uint8_t>(sc - 0x54);
                return u16((v / 10 + 4) << 8 | (v % 10 + 1));
            }
            bool found;
            std::uint16_t k = scan_cs(0x850, 0x32, sc, found);
            if (!found) { // 0923
                sdw(0x199E, u16(sc << 8));
                return 0x0A00;
            }
            if (k >= 0x24)
                return u16(0x0200 | (k - 0x24));
            return u16(0x0800 | k);
        }
        if (al < 0x20) { // 08DF
            static const std::uint16_t keys[] = {0x011B, 0x1C0D, 0x1C0A, 0x0E08};
            for (std::uint16_t i = 0; i < 4; ++i)
                if (ax == keys[i])
                    return u16(0x0100 | i);
            if (ax == 0x0F09)
                return 0x0105;
            return u16(0x0700 | lo(u16(ax - 1)));
        }
        if (al == 0x20)
            return al;
        if (ah >= 0x37) { // 0909
            if (ah >= 0x54) {
                sdw(0x199E, ax);
                return 0x0A00;
            }
            bool found;
            std::uint16_t k = scan_cs(0x882, 0x0F, al, found);
            set_hi(k, 9);
            return k;
        }
        if (al == 0x7F && ah == 0x0E)
            return 0x0104;
        return al;
    }

    std::uint16_t cs_seg() const { return cs_; }

private:
    Program& x_;
    std::uint16_t cs_, dseg_;
    std::uint16_t last_seg_ = 0, last_off_ = 0;
};

// ---- far entry points ----

// orig: XP01 2819:0000 cursor_set_pos(x, y) – clamped to DS:03AA…03B0, redrawn when shown.
void Program::cursor_set_pos(std::int16_t x, std::int16_t y)
{
    Input in(*this);
    in.reset();
    std::int16_t cx = x, dx = y;
    if (!(s16(ds.u16(in_ds(0x3AA))) < cx))
        cx = s16(ds.u16(in_ds(0x3AA)));
    else if (!(s16(ds.u16(in_ds(0x3AE))) >= cx))
        cx = s16(ds.u16(in_ds(0x3AE)));
    if (!(s16(ds.u16(in_ds(0x3AC))) < dx))
        dx = s16(ds.u16(in_ds(0x3AC)));
    else if (!(s16(ds.u16(in_ds(0x3B0))) >= dx))
        dx = s16(ds.u16(in_ds(0x3B0)));
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    if (st & 1) {
        ds.set16(in_ds(0x3B6), 0xFFFF);
        ds.set16(in_ds(0x47E), 0);
        ds.set16(in_ds(0x480), 0);
        std::uint16_t ox = ds.u16(in_ds(0x486)), oy = ds.u16(in_ds(0x488));
        ds.set16(in_ds(0x486), u16(cx));
        ds.set16(in_ds(0x488), u16(dx));
        if (ox != u16(cx) || oy != u16(dx)) {
            std::uint16_t px = ds.u16(in_ds(0x48E)), py = ds.u16(in_ds(0x490));
            ds.set16(in_ds(0x48A), u16(ds.u16(in_ds(0x486)) + ds.u16(in_ds(0x3A2))));
            ds.set16(in_ds(0x48C), u16(ds.u16(in_ds(0x488)) + ds.u16(in_ds(0x3A4))));
            in.zones_and_anim(ds.u16(in_ds(0x396)) | 3);
            in.save_bg();
            in.move_overlap(px, py);
            in.draw();
            in.restore_bg(px, py);
            ds.set16(in_ds(0x396), 0);
        }
        ds.set16(in_ds(0x3B6), st);
    } else {
        ds.set16(in_ds(0x486), u16(cx));
        ds.set16(in_ds(0x488), u16(dx));
        ds.set16(in_ds(0x47E), 0);
        ds.set16(in_ds(0x480), 0);
        in.zones_and_anim(ds.u16(in_ds(0x396)) | 3);
    }
}

// orig: XP01 2819:01A2 input_peek_event – DS:19A6 without taking a key.
FarPtr Program::input_peek_event()
{
    Input(*this).build_event();
    return {in_ds(0x19A6), ds.seg()};
}

// orig: XP01 2819:01B0 input_get_event – with keys (translated, then the mapping table).
FarPtr Program::input_get_event()
{
    Input(*this).get_event();
    return {in_ds(0x19A6), ds.seg()};
}

// orig: XP01 2819:0210 zone_remove – despite the name it (re)links the zone at the front.
void Program::zone_remove(FarPtr z)
{
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), 0xFFFF);
    Input(*this).push_front(z.seg, z.off);
    ds.set16(in_ds(0x396), 0xFFFF);
    ds.set16(in_ds(0x3B6), st);
}

// orig: XP01 2819:0233 zone_drop_first(n) – the list starts after the first n entries.
void Program::zone_drop_first(std::uint16_t n)
{
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), 0xFFFF);
    ds.set16(in_ds(0x396), 0xFFFF);
    std::uint16_t cx = u16(n + 1);
    FarPtr p{in_ds(0x496), ds.seg()};
    do {
        p = mem.ptr(p.seg, p.off);
        --cx;
    } while (cx != 0 && !p.null());
    ds.set_ptr(in_ds(0x496), p);
    ds.set16(in_ds(0x3B6), st);
}

// orig: XP01 2819:03CA cursor_save_bg_from(dst, src) – background under the cursor from a
// buffer laid out like the screen (src + DS:0492).
void Program::cursor_save_bg_from(FarPtr dst, FarPtr src) { Input(*this).save_bg_from(false, src, dst); }

// orig: XP01 2819:0409 cursor_draw_to(img, dst)
void Program::cursor_draw_to(FarPtr img, FarPtr dst) { Input(*this).draw_to(img, dst); }

// orig: XP01 2819:0544 kbd_restore
void Program::kbd_restore()
{
    Input in(*this);
    const std::uint16_t cs = in.cs_seg();
    if (mem.u16(cs, in_cs(0x454)) == in_cs(0x053E))
        return;
    in.call_199c();
    mem.set16(cs, in_cs(0x454), in_cs(0x053E));
    ds.set16(in_ds(0x199C), in_cs(0x0543));
}

// orig: XP01 2819:055F kbd_set_keymap(scancodes[12]) – CS:0462 + scancode = key 1..12; a
// scancode of 60h reaches CS:04C2 (the game-keys switch), as in the original.
void Program::kbd_set_keymap(FarPtr p)
{
    const std::uint16_t cs = core::ghidra_seg(lay_.input);
    for (std::uint16_t i = 0; i < 0x60; ++i)
        mem.set8(cs, in_cs(u16(0x462 + i)), 0);
    for (std::uint16_t k = 1; k <= 12; ++k) {
        std::uint8_t sc = b(p, k - 1);
        if (sc <= 0x60)
            mem.set8(cs, in_cs(u16(0x462 + sc)), static_cast<std::uint8_t>(k));
    }
}

// orig: XP01 2819:0590 kbd_gamekeys_mode(on) – < 0 only queries; 0 also clears the states.
std::int16_t Program::kbd_gamekeys_mode(std::int16_t on)
{
    const std::uint16_t cs = core::ghidra_seg(lay_.input);
    std::int16_t old = static_cast<std::int8_t>(mem.u8(cs, in_cs(0x4C2)));
    if (on < 0)
        return old;
    if (on > 0) {
        mem.set8(cs, in_cs(0x4C2), 1);
        return old;
    }
    mem.set8(cs, in_cs(0x4C2), 0);
    for (int i = 0; i < 12; ++i)
        mem.set8(cs, in_cs(u16(0x456 + i)), 0);
    return old;
}

std::uint16_t Program::kbd_peek() { return Input(*this).peek_near(); } // orig: XP01 2819:07E9
std::uint16_t Program::kbd_get() { return Input(*this).get_near(); }   // orig: XP01 2819:0843
void Program::kbd_flush() { Input(*this).buffered_flush(); }           // orig: XP01 2819:0847 / 099D

// orig: XP01 2819:07ED kbd_wait – spins with interrupts enabled until a key is in the ring.
std::uint16_t Program::kbd_wait()
{
    Input in(*this);
    const std::uint16_t cs = in.cs_seg();
    if (mem.u16(cs, in_cs(0x454)) != in_cs(0x0720))
        in.buffered_install();
    while (!replay && mem.u16(cs, in_cs(0x710)) == mem.u16(cs, in_cs(0x712)))
        cpu_spin();
    return in.get_near();
}

std::uint16_t Program::key_peek_event() { return Input(*this).key_peek_event(); } // orig: XP01 2819:0987
std::uint16_t Program::key_next_event() { return Input(*this).key_next_event(); } // orig: XP01 2819:098D

// orig: XP01 2819:0993 key_wait_event
std::uint16_t Program::key_wait_event()
{
    for (;;) {
        std::uint16_t ax = Input(*this).key_next_event();
        if (ax)
            return ax;
        cpu_spin();
    }
}

// orig: XP01 2819:09A1 key_translate_far
std::uint16_t Program::key_translate(std::uint16_t key) { return Input(*this).translate(key); }

// orig: XP01 2819:09B0 zone_remove_checked – 1 = was in the list.
std::uint16_t Program::zone_remove_checked(FarPtr z)
{
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), 0xFFFF);
    ds.set16(in_ds(0x396), 0xFFFF);
    bool found = Input(*this).unlink(z.seg, z.off);
    ds.set16(in_ds(0x3B6), st);
    return found ? 1 : 0;
}

// orig: XP01 2819:0A35 zone_append / 0A67 / 0A8E (near; reachable only inside the module)
void Program::zone_append(FarPtr z) { Input(*this).append(z.seg, z.off); }
void Program::zone_insert_before(FarPtr z, FarPtr n) { Input(*this).insert_before(z.seg, z.off, n.seg, n.off); }
void Program::zone_insert_after(FarPtr z, FarPtr n) { Input(*this).insert_after(z.seg, z.off, n.seg, n.off); }

// orig: XP01 2819:0AB0 cursor_show – returns the previous "shown" bit.
std::uint16_t Program::cursor_show()
{
    Input in(*this);
    std::uint16_t ax = ds.u16(in_ds(0x3B6));
    if (ax & 0x8000) {
        if (replay) // frame comparison: slot runs of the original while frozen (framereplay.h)
            replay->frozen_ticks(*this);
        std::uint16_t bx = ds.u16(in_ds(0x3B8));
        if (bx) {
            bx = u16(bx << 1);
            if (!(s16(bx) < s16(ds.u16(in_ds(0x464)))))
                in.reset();
            in.tick(!(ds.u8(in_ds(0x3B6)) & 1));
            ax = ds.u16(in_ds(0x3B6));
        }
    }
    if (!(ax & 1)) {
        ds.set16(in_ds(0x3B6), 0xFFFF);
        in.save_bg();
        in.draw();
    }
    ds.set16(in_ds(0x3B6), u16((ax & 0x7FFF) | 1));
    return ax & 1;
}

// orig: XP01 2819:0B02 cursor_hide – returns the previous "shown" bit; sets the freeze bit.
std::uint16_t Program::cursor_hide()
{
    std::uint16_t ax = ds.u16(in_ds(0x3B6));
    if (ax & 1) {
        ds.set16(in_ds(0x3B6), 0xFFFF);
        Input(*this).restore_bg_cur();
    }
    ds.set16(in_ds(0x3B6), u16((ax & 0xFFFE) | 0x8000));
    return ax & 1;
}

// orig: XP01 2819:0B2A cursor_hide_in_rect(x, y, w, h) – hides the cursor if it overlaps
// the rectangle (returns 1), else −1; both set the freeze bit.
std::int16_t Program::cursor_hide_in_rect(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht)
{
    std::uint16_t ax = u16(ds.u16(in_ds(0x3B6)) | 0x8000);
    if (ax & 1) {
        ds.set16(in_ds(0x3B6), 0xFFFF);
        FarPtr f = ds.ptr(in_ds(0x3CC));
        auto overlap = [](std::uint16_t a, std::uint16_t c, std::uint16_t len_a, std::uint16_t len_c) {
            if (a < c) // "sub; jb": add the rectangle's length, overlap if it carries
                return static_cast<std::uint32_t>(u16(a - c)) + len_a > 0xFFFF;
            return u16(a - c) < len_c;
        };
        bool ox = overlap(x, ds.u16(in_ds(0x48E)), wd, w(f));
        bool oy = ox && overlap(y, ds.u16(in_ds(0x490)), ht, w(f, 2));
        if (!oy) {
            ds.set16(in_ds(0x3B6), ax);
            return -1;
        }
        Input(*this).restore_bg_cur();
    }
    ds.set16(in_ds(0x3B6), ax & 0xFFFE);
    return static_cast<std::int16_t>(ax & 1);
}

// orig: XP01 2819:0B8A cursor_freeze – returns the previous freeze bit.
std::uint16_t Program::cursor_freeze()
{
    std::uint16_t ax = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), ax | 0x8000);
    return ax & 0x8000;
}

// orig: XP01 2819:0B9A cursor_unfreeze – catches up on the timer ticks that were skipped.
std::uint16_t Program::cursor_unfreeze()
{
    Input in(*this);
    std::uint16_t ax = ds.u16(in_ds(0x3B6));
    if (ax & 0x8000) {
        if (replay) // frame comparison: slot runs of the original while frozen (framereplay.h)
            replay->frozen_ticks(*this);
        std::uint16_t bx = ds.u16(in_ds(0x3B8));
        if (bx) {
            if (!(s16(bx) < s16(ds.u16(in_ds(0x464)))))
                in.reset();
            in.tick(!(ds.u8(in_ds(0x3B6)) & 1));
            ax = ds.u16(in_ds(0x3B6));
        }
    }
    ds.set16(in_ds(0x3B6), ax & 0x7FFF);
    return ax & 0x8000;
}

// orig: XP01 2819:0BE0 cursor_define_shape(src, dst) – 32-byte shape definition.
void Program::cursor_define_shape(FarPtr src, FarPtr dst)
{
    Input in(*this);
    in.reset();
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), 0xFFFF);
    const bool shown = st & 1;
    if (shown)
        in.restore_bg_cur();
    for (int i = 0; i < 0x20; i += 2)
        setw(dst, i, w(src, i));
    if (dst.off == ds.u16(in_ds(0x3D0)) && dst.seg == ds.u16(in_ds(0x3D2))) {
        ds.set16(in_ds(0x47E), 0);
        ds.set16(in_ds(0x480), 0);
        in.zones_and_anim(7);
    }
    in.select_shape();
    if (shown) {
        in.save_bg();
        in.draw();
    }
    ds.set16(in_ds(0x3B6), st);
}

// orig: XP01 2819:0C80 input_init – mouse present (INT 33h vector and reset), state, then
// the module's init table (2818:0000: keyboard hook 04C3, ring 0714). Returns DS:0394.
std::uint16_t Program::input_init()
{
    Input in(*this);
    ds.set16(in_ds(0x49E), in_cs(0x0D0E));
    ds.set16(in_ds(0x4A0), in_cs(0x0D0E));
    std::uint16_t ax = 0;
    if ((mem.u16(0, 0xCC) | mem.u16(0, 0xCE)) && mouse_reset()) { // INT 33h vector, AX = 0
        mouse_read_mickeys();                                     // 2 (hide), 0Bh (discard)
        ax = 1;
    }
    ds.set16(in_ds(0x394), ax);
    ds.set16(in_ds(0x3B6), 0);
    ds.set16(in_ds(0x3C4), 0);
    ds.set16(in_ds(0x3C6), 0);
    in.select_shape();
    ds.set16(in_ds(0x396), 0xFFFF);
    in.zones_and_anim(0xFFFF);
    // 04C3 with ZF = 1: hook INT 9 once (DS:198A): old vector to CS:0450, handler 050A
    // (INT 21h/35h, 25h on the interrupt table), cursor keys on.
    if (ds.u16(in_ds(0x198A)) == 0) {
        ds.set16(in_ds(0x198A), 0xFFFF);
        mem.set16(in.cs_seg(), in_cs(0x450), mem.u16(0, 0x24));
        mem.set16(in.cs_seg(), in_cs(0x452), mem.u16(0, 0x26));
        mem.set16(0, 0x24, in_cs(0x050A));
        mem.set16(0, 0x26, in.cs_seg());
        ds.set16(in_ds(0x49E), in_cs(0x05C2));
    }
    // 0714 with ZF = 1: empty ring.
    mem.set16(in.cs_seg(), in_cs(0x710), 0);
    mem.set16(in.cs_seg(), in_cs(0x712), 0);
    return ds.u16(in_ds(0x394));
}

// orig: XP01 2819:0CEE input_shutdown – table with ZF = 0: INT 9 back (DS:198A).
void Program::input_shutdown()
{
    if (ds.u16(in_ds(0x198A)) == 0xFFFF) {
        const std::uint16_t cs = core::ghidra_seg(lay_.input);
        ds.set16(in_ds(0x198A), 0);
        mem.set16(0, 0x24, mem.u16(cs, in_cs(0x450)));
        mem.set16(0, 0x26, mem.u16(cs, in_cs(0x452)));
    }
}

// orig: XP01 2819:0D10 input_timer_slot(ticks) – timer slot 0 (50 Hz).
void Program::input_timer_slot(std::uint16_t ticks)
{
    if (replay && !replay->slot_begin(s16(ds.u16(in_ds(0x3B6))) < 0)) // frame comparison (framereplay.h)
        return;
    struct SlotEnd {
        FrameReplay* r;
        ~SlotEnd() { if (r) r->slot_end(); }
    } slot_end{replay};
    ds.set16(in_ds(0x3B8), u16(ds.u16(in_ds(0x3B8)) + ticks));
    ds.set16(in_ds(0x466), u16(ds.u16(in_ds(0x466)) + ticks));
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    if (s16(st) < 0)
        return;
    Input(*this).tick(st == 0);
}

// orig: XP01 2819:1297 cursor_refresh_shape
void Program::cursor_refresh_shape()
{
    Input in(*this);
    std::uint16_t st = ds.u16(in_ds(0x3B6));
    ds.set16(in_ds(0x3B6), st | 0x8000);
    std::uint16_t ax = ds.u16(in_ds(0x3BC));
    if (ax == 0x40) {
        ax = 0xFFFF;
        ds.set16(in_ds(0x396), 0xFFFF);
    }
    ds.set16(in_ds(0x3C6), ax);
    in.select_shape();
    in.reset();
    ds.set16(in_ds(0x3B6), st);
}

// orig: XP01 2819:15B1 input_reset_far
void Program::input_reset() { Input(*this).reset(); }

// Keyboard interrupt (IRQ 1) with a make/break scancode: the game-keys handler (050A) takes
// mapped keys; otherwise the chain (CS:0454) goes to the BIOS (053E) or to the buffered
// handler (0720), which blocks Pause, Ctrl+Break/ScrollLock and Ctrl+Alt+Del, lets the BIOS
// store the key and moves the BIOS buffer into the ring CS:06D0. `bios_word` is the word the
// BIOS would store (scancode << 8 | character, 0 = none), see core::bios_key_word.
void Program::kbd_irq(std::uint8_t scancode, std::uint16_t bios_word)
{
    const std::uint16_t cs = core::ghidra_seg(lay_.input);
    if (mem.u16(0, 0x24) != in_cs(0x050A) || mem.u16(0, 0x26) != cs) { // handler not installed
        bios_int9(scancode, bios_word);
        return;
    }
    if (mem.u8(cs, in_cs(0x4C2)) && (scancode & 0x7F) < 0x60) {
        std::uint8_t k = mem.u8(cs, in_cs(u16(0x462 + (scancode & 0x7F))));
        if (k != 0) {
            mem.set8(cs, in_cs(u16(0x456 + k - 1)), (scancode & 0x80) ? 0 : 1);
            return;
        }
    }
    const bool buffered = mem.u16(cs, in_cs(0x454)) == in_cs(0x0720);
    if (buffered) {
        if (scancode == 0xE1)
            return;
        std::uint8_t sh = mem.u8(0x40, 0x17);
        if ((sh & 4) && (scancode == 0x45 || scancode == 0x46 || (scancode == 0x53 && (sh & 8))))
            return;
    }
    bios_int9(scancode, bios_word);
    if (!buffered)
        return;
    std::uint16_t si = mem.u16(cs, in_cs(0x712));
    std::uint16_t bx = mem.u16(0x40, 0x1A);
    while (bx != mem.u16(0x40, 0x1C)) {
        mem.set16(cs, in_cs(u16(0x6D0 + si)), mem.u16(0x40, bx));
        si = u16((si + 2) & 0x3E);
        if (mem.u16(cs, in_cs(0x710)) != si)
            mem.set16(cs, in_cs(0x712), si);
        bx = u16(bx + 2);
        if (!(bx < mem.u16(0x40, 0x82)))
            bx = mem.u16(0x40, 0x80);
        mem.set16(0x40, 0x1A, bx);
    }
}

// Minimal BIOS INT 9: shift states in 0040:0017 and the key word in the BIOS ring
// (0040:001A head, 001C tail, 0080/0082 bounds). The platform computes the word.
void Program::bios_int9(std::uint8_t scancode, std::uint16_t word)
{
    std::uint8_t sh = mem.u8(0x40, 0x17);
    const bool up = scancode & 0x80;
    auto flag = [&](std::uint8_t bit) { sh = up ? static_cast<std::uint8_t>(sh & ~bit) : static_cast<std::uint8_t>(sh | bit); };
    switch (scancode & 0x7F) {
    case 0x36: flag(1); break; // right shift
    case 0x2A: flag(2); break; // left shift
    case 0x1D: flag(4); break; // ctrl
    case 0x38: flag(8); break; // alt
    default:
        if (!up && word) {
            std::uint16_t tail = mem.u16(0x40, 0x1C);
            std::uint16_t next = u16(tail + 2);
            if (!(next < mem.u16(0x40, 0x82)))
                next = mem.u16(0x40, 0x80);
            if (next != mem.u16(0x40, 0x1A)) {
                mem.set16(0x40, tail, word);
                mem.set16(0x40, 0x1C, next);
            }
        }
        break;
    }
    mem.set8(0x40, 0x17, sh);
}

} // namespace bifi::engine
