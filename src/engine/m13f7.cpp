// Bi-Fi 2 source port – XP01 module 13F7: sprite animation and the ANIS interpreter.
// Sprite entries (20h bytes; objects 30h) and ANIS objects (78h + 2·n bytes) are used in
// place in the emulated memory. Doc: docs/formats/ani.md, docs/modules/anim.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"
#include "engine/framereplay.h"

#include "core/rng.h"

namespace bifi::engine {

// The near routines of 13F7. Register values the original takes over from its callers are
// kept here (see the UNVERIFIED notes at their use).
class Xp01::Anim {
public:
    explicit Anim(Xp01& x) : x(x) {}

    void select_base(FarPtr a);
    std::int16_t check_trigger(FarPtr a);                       // 0436
    std::uint16_t start_sequence(FarPtr a, std::uint16_t n);    // 0532
    void jump(FarPtr a, std::uint16_t off);                     // 05BF
    void run(FarPtr spr);                                       // 05F2
    void step_linked(FarPtr spr);                               // 0C6B
    void step_parts(FarPtr spr);                                // 0CF9
    std::uint16_t op(std::uint8_t opc, FarPtr a, FarPtr ip);    // table DS:0514
    std::uint16_t op_end(FarPtr a);                             // 0D37
    std::uint16_t op_return(FarPtr a);                          // 0D7D
    std::uint16_t op_loop_end(FarPtr a);                        // 0E66
    std::uint16_t op_zone(FarPtr a, FarPtr ip);                 // 13A3
    void seq_end(FarPtr a) { op_end(a); }                       // 163B / 164C / 165D
    void set_frame_dur(FarPtr a, std::uint8_t f, std::uint16_t d);                      // 166E
    void set_frame_rnddur(FarPtr a, std::uint8_t f, std::uint16_t lo, std::uint16_t hi); // 1688
    std::uint16_t frame_duration(FarPtr a);                     // 16AE
    void start_frameseq(FarPtr a, std::uint8_t state);          // 179E
    std::int16_t rnd_between(std::int16_t a, std::int16_t b);   // 181E
    std::uint16_t push_return(FarPtr a);                        // 1844
    void move_sprite(FarPtr a, std::uint16_t px, std::uint16_t py); // 187F
    void update_parts(FarPtr a);                                // 18CE
    void anim_step(FarPtr spr);                                 // 011C
    std::uint16_t sprite_extent(FarPtr spr, std::int16_t& w, std::int16_t& h);

    FarPtr base() const { return x.ds.ptr(0x1D32); }

    Xp01& x;
};

namespace {
// lxmul + lxrsh 8 of 0001/14B5: sign-extended size times the unsigned scale, >> 8.
std::int16_t scale_size(std::int16_t v, std::uint16_t scale)
{
    const auto p = static_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(v) * static_cast<std::int64_t>(scale)));
    return static_cast<std::int16_t>(p >> 8);
}
} // namespace

// Image size of the sprite's current frame (DS:2D24[+08] table, frame +0A), scaled by
// +0E/+10 unless 0 or 100h.
std::uint16_t Xp01::Anim::sprite_extent(FarPtr spr, std::int16_t& w, std::int16_t& h)
{
    FarPtr tbl = x.ds.ptr(static_cast<std::uint16_t>(0x2D24 + (x.b(spr, 8) << 2)));
    FarPtr img = x.ptr(tbl, static_cast<std::uint16_t>(x.w(spr, 0xA) << 2));
    w = static_cast<std::int16_t>(x.w(img));
    h = static_cast<std::int16_t>(x.w(img, 2));
    const std::uint16_t sx = x.w(spr, 0xE), sy = x.w(spr, 0x10);
    if (sx != 0 && sx != 0x100)
        w = scale_size(w, sx);
    if (sy != 0 && sy != 0x100)
        h = scale_size(h, sy);
    return 0;
}

// orig: XP01 13F7:0001 sprite_mark_dirty(spr) – flag 80h; unless the sprite is a visible,
// unanimated one (+01 = 0, flags & 3 = 1), its rectangle (scaled, anchor +03: 1 centre,
// 2 foot) is marked dirty with one extra pixel in each direction.
void Xp01::sprite_mark_dirty(FarPtr spr)
{
    setb(spr, 2, b(spr, 2) | 0x80);
    if (b(spr, 1) == 0 && (b(spr, 2) & 3) == 1)
        return;
    std::int16_t px = static_cast<std::int16_t>(w(spr, 4)), py = static_cast<std::int16_t>(w(spr, 6));
    std::int16_t sw, sh;
    Anim(*this).sprite_extent(spr, sw, sh);
    switch (b(spr, 3)) {
    case 1:
        px = static_cast<std::int16_t>(px - (sw >> 1));
        py = static_cast<std::int16_t>(py - (sh >> 1));
        break;
    case 2:
        px = static_cast<std::int16_t>(px - (sw >> 1));
        py = static_cast<std::int16_t>(py - sh);
        break;
    default:
        break;
    }
    dirty_mark(px, py, static_cast<std::int16_t>(sw + 1), static_cast<std::int16_t>(sh + 1));
}

// orig: XP01 13F7:011C sprite_anim_step(spr) – advances the sprite by its mode +12 (table
// CS:02BA) until the wait +16 is positive again; marks the new frame dirty if it changed.
void Xp01::Anim::anim_step(FarPtr spr)
{
    const std::uint16_t old = x.w(spr, 0xA);
    auto next = [&] {
        std::uint8_t f = static_cast<std::uint8_t>(x.b(spr, 9) + 1);
        x.setb(spr, 9, f);
        if (f >= x.b(spr, 0x15))
            x.setb(spr, 9, 0);
    };
    auto set_frame = [&] { x.setw(spr, 0xA, static_cast<std::uint16_t>(x.w(spr, 0xC) + x.b(spr, 9))); };
    for (;;) {
        std::uint16_t si = x.b(spr, 0x14);
        switch (x.b(spr, 0x12)) {
        case 0:
            break;
        case 6:
            x.sprite_mark_dirty(spr);
            x.actor_sync_step(spr);
            [[fallthrough]];
        case 1:
            next();
            set_frame();
            break;
        case 2: { // ping-pong over +15 frames
            next();
            const std::uint8_t f = x.b(spr, 9), n = x.b(spr, 0x15);
            if (static_cast<std::int16_t>(f) < static_cast<std::int16_t>(n >> 1))
                set_frame();
            else
                x.setw(spr, 0xA, static_cast<std::uint16_t>(x.w(spr, 0xC) + n - f));
            break;
        }
        case 3: { // random walk: the parity of the randomised wait picks the direction
            si = static_cast<std::uint16_t>(si + x.rnd_range(0, static_cast<std::uint16_t>((si >> 1) + 1)));
            if (si & 1) {
                next();
            } else if (x.b(spr, 9) == 0) {
                x.setb(spr, 9, static_cast<std::uint8_t>(x.b(spr, 0x15) - 1));
            } else {
                x.setb(spr, 9, static_cast<std::uint8_t>(x.b(spr, 9) - 1));
            }
            set_frame();
            break;
        }
        case 4:
        case 5:
            x.setb(spr, 0x12, 0);
            break;
        case 7:
        case 10: // 0D26: thunk to 0C6B
            step_linked(spr);
            si = 0;
            break;
        case 8:
            step_parts(spr);
            si = 0;
            break;
        case 9:
            x.setw(spr, 0x16, 0x7FFF);
            si = 0;
            break;
        default:
            if (!x.ds.ptr(0x2D1C).null())
                x.far_call(x.ds.ptr(0x2D1C), {spr.off, spr.seg, 0});
            else
                x.setb(spr, 0x12, 0);
            break;
        }
        x.setw(spr, 0x16, static_cast<std::uint16_t>(x.w(spr, 0x16) + si));
        if (static_cast<std::int16_t>(x.w(spr, 0x16)) > 0)
            break;
    }
    if (x.w(spr, 0xA) != old)
        x.sprite_mark_dirty(spr);
}

// orig: XP01 13F7:02D0 sprites_update(dt) – every sprite (and object) of every layer of the
// room (*DS:2CFC: +0C layer count, +18 layers à 14h {+02 count, +0C sprites, +10 objects})
// that is visible (+02 bit 0) and animated (+12 != 0) waits dt less; due ones are stepped.
void Xp01::sprites_update(std::int16_t dt)
{
    Anim an(*this);
    FarPtr room = ds.ptr(0x2CFC);
    FarPtr layer = ptr(room, 0x18);
    std::uint16_t di = w(room, 0xC);
    auto due = [&](FarPtr s) {
        if (!(b(s, 2) & 1) || b(s, 0x12) == 0)
            return;
        setw(s, 0x16, static_cast<std::uint16_t>(w(s, 0x16) - dt));
        if (static_cast<std::int16_t>(w(s, 0x16)) <= 0) {
            anis_caller_di = di;
            an.anim_step(s);
        }
    };
    while (di-- != 0) {
        FarPtr s = ptr(layer, 0xC);
        for (std::uint16_t n = w(layer, 2); n != 0; --n) {
            due(s);
            s.off += 0x20;
        }
        for (FarPtr o = ptr(layer, 0x10); !o.null(); o = ptr(o, 0x20))
            due(o);
        layer.off += 0x14;
    }
}

// orig: XP01 13F7:03A0 sprite_set_frame(spr, frame) – frame < 0 hides the sprite.
void Xp01::sprite_set_frame(FarPtr spr, std::int16_t frame)
{
    if (frame < 0) {
        sprite_mark_dirty(spr);
        setb(spr, 2, b(spr, 2) | 2);
        if (b(spr, 0x12) == 7)
            setb(ptr(spr, 0x18), 9, 0xFF);
        return;
    }
    setb(spr, 9, static_cast<std::uint8_t>(frame));
    const std::uint16_t cx = static_cast<std::uint16_t>(w(spr, 0xC) + b(spr, 9));
    if (w(spr, 0xA) != cx || (b(spr, 2) & 2)) {
        setb(spr, 2, b(spr, 2) & 0xFD);
        setw(spr, 0xA, cx);
        sprite_mark_dirty(spr);
    }
    if (b(spr, 0x12) == 7)
        setb(ptr(spr, 0x18), 9, static_cast<std::uint8_t>(frame));
}

// Sequence base DS:1D32: global ANI (DS:1F30) for objects with +74 = 0, else the room's
// ANI block (DS:2D18).
void Xp01::Anim::select_base(FarPtr a)
{
    x.ds.set_ptr(0x1D32, x.w(a, 0x74) == 0 ? x.ds.ptr(0x1F30) : x.ds.ptr(0x2D18));
}

// orig: XP01 13F7:0436 anis_check_trigger(a) – pending sequence +06 if the trigger (+10)
// fires: state 0 always; state 1 never; kind 1 always, 2 frame == +12, 3 frame in the list
// *+12, 4 table *+12 {?, frame, sequence (FFh any)} → ~index (jump).
std::int16_t Xp01::Anim::check_trigger(FarPtr a)
{
    const std::uint8_t st = x.b(a, 7);
    if (st == 0)
        return x.b(a, 6);
    if (st == 1)
        return 0;
    switch (static_cast<std::uint16_t>(x.b(a, 0x10) - 1)) {
    case 0:
        return x.b(a, 6);
    case 1:
        return x.b(a, 9) == x.b(a, 0x12) ? x.b(a, 6) : 0;
    case 2: {
        FarPtr t = x.ptr(a, 0x12);
        const std::uint16_t f = x.b(a, 9);
        for (std::uint16_t dx = x.b(t); dx-- != 0;)
            if (x.b(t + dx, 1) == f)
                return x.b(a, 6);
        return 0;
    }
    case 3: {
        FarPtr t = x.ptr(a, 0x12);
        const std::uint16_t f = x.b(a, 9);
        for (std::int16_t dx = 0; static_cast<std::int16_t>(x.b(t)) > dx; ++dx) {
            FarPtr e = t + static_cast<std::uint16_t>(dx << 2);
            if (x.b(e, 1) == f && (x.b(e, 2) == 0xFF || x.b(e, 2) == x.b(a, 5)))
                return static_cast<std::int16_t>(~dx);
        }
        return 0;
    }
    default:
        return 0;
    }
}

// orig: XP01 13F7:0532 anis_start_sequence(a, n) – 0 (and end) if n is out of range or the
// sequence offset +78[n] is 0.
std::uint16_t Xp01::Anim::start_sequence(FarPtr a, std::uint16_t n)
{
    select_base(a);
    std::uint16_t off = 0;
    if (x.b(a, 4) > n)
        off = x.w(a, static_cast<std::uint16_t>(0x78 + (n << 1)));
    if (off == 0) {
        seq_end(a);
        return 0;
    }
    x.setb(a, 7, 1);
    x.setb(a, 5, static_cast<std::uint8_t>(n));
    x.setptr(a, 0x68, base() + off);
    x.setb(a, 0x16, 0);
    x.setb(a, 0x17, 0);
    x.setb(a, 6, 0);
    x.setb(a, 0x10, x.b(a, 0x10) & 0x7F);
    return 1;
}

// orig: XP01 13F7:05BF anis_jump(a, off) – off 0 ends the sequence.
void Xp01::Anim::jump(FarPtr a, std::uint16_t off)
{
    if (off == 0) {
        seq_end(a);
        return;
    }
    x.setb(a, 7, 1);
    x.setptr(a, 0x68, base() + off);
}

// orig: XP01 13F7:05F2 anis_run(spr) – state machine of the sprite's ANIS object (state +07,
// table CS:0C5D): 0 idle (+16 += F0h), 1/2 execute, 3/4 frame list forward (4: then 5),
// 5 backward, 6 random walk. Opcodes < 19h through DS:0514; ≥ 19h groups 80h…A0h (frames).
void Xp01::Anim::run(FarPtr spr)
{
    FarPtr a = x.ptr(spr, 0x18);
    if (a.null())
        return;
    select_base(a);
    if (x.b(a, 6) != 0) {
        const std::int16_t r = check_trigger(a);
        if (r > 0) {
            start_sequence(a, static_cast<std::uint16_t>(r - 1));
        } else if (r < 0) {
            x.setb(a, 0x10, x.b(a, 0x10) | 0x80);
            FarPtr e = x.ptr(a, 0x12) + static_cast<std::uint16_t>(static_cast<std::uint16_t>(~r) << 2);
            jump(a, x.w(e, 3));
        }
    }
    // DI of the caller (the layer counter of sprites_update); only used by the invalid
    // frame-opcode variants 6/7 (IP += DI). Confirmed by tests/re/test_anis_synth_vs_original.py.
    std::uint16_t di = x.anis_caller_di;
    std::uint16_t si = 0;
    std::uint16_t again;
    do {
        again = 0;
        const FarPtr fs = x.ptr(a, 0x6C);
        auto finish = [&] { // 0BC5: frame list done, continue behind it
            x.setb(a, 7, 2);
            x.setptr(a, 0x68, fs + static_cast<std::uint16_t>(static_cast<std::uint16_t>(si * di) + 1));
        };
        auto advance = [&](std::uint16_t n) { // 0A3A
            FarPtr ip = x.ptr(a, 0x68);
            ip.off = static_cast<std::uint16_t>(ip.off + n);
            x.setptr(a, 0x68, ip);
            x.setb(a, 7, 2);
        };
        switch (x.b(a, 7)) {
        case 0:
            x.setw(spr, 0x16, static_cast<std::uint16_t>(x.w(spr, 0x16) + 0xF0));
            break;
        case 2:
            x.setb(a, 7, 1);
            [[fallthrough]];
        case 1: {
            const FarPtr ip = x.ptr(a, 0x68);
            const std::uint8_t opc = x.b(ip);
            if (opc < 0x19) {
                again = op(opc, a, ip);
                break;
            }
            auto at = [&](std::uint16_t i) { return x.b(ip, i); };
            switch (opc & 0xF8) {
            case 0x80: // frame [, duration [range]]
                switch (opc & 7) {
                case 0:
                    set_frame_dur(a, at(1), x.b(a, 0xE));
                    di = 2;
                    break;
                case 1:
                    set_frame_rnddur(a, at(1), x.b(a, 0xC), x.b(a, 0xD));
                    di = 2;
                    break;
                case 2:
                case 4:
                    set_frame_dur(a, at(1), at(2));
                    di = 3;
                    break;
                case 3:
                case 5:
                    set_frame_rnddur(a, at(1), at(2), at(3));
                    di = 4;
                    break;
                default:
                    seq_end(a);
                    break;
                }
                advance(di);
                break;
            case 0x88:
                start_frameseq(a, 3);
                x.setb(a, 0xA, 0);
                again = 1;
                break;
            case 0x90:
                start_frameseq(a, 4);
                x.setb(a, 0xA, 0);
                again = 1;
                break;
            case 0x98: {
                start_frameseq(a, 6);
                std::uint16_t n = x.b(x.ptr(a, 0x6C));
                if (x.b(a, 0xA) >= n)
                    x.setb(a, 0xA, 0);
                n = n > 0x7F ? 0xFF : static_cast<std::uint16_t>(n + n);
                x.setb(a, 0xB, static_cast<std::uint8_t>(n));
                again = 1;
                break;
            }
            case 0xA0: { // random choice among n frames
                auto pick = [&](std::uint16_t cnt) { return rnd_between(0, static_cast<std::int16_t>(cnt - 1)); };
                switch (opc & 7) {
                case 0: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(1)));
                    set_frame_dur(a, x.b(ip + r, 2), x.b(a, 0xE));
                    di = static_cast<std::uint16_t>(at(1) + 2);
                    break;
                }
                case 1: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(1)));
                    set_frame_rnddur(a, x.b(ip + r, 2), x.b(a, 0xC), x.b(a, 0xD));
                    di = static_cast<std::uint16_t>(at(1) + 2);
                    break;
                }
                case 2: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(2)));
                    set_frame_dur(a, x.b(ip + r, 3), at(1));
                    di = static_cast<std::uint16_t>(at(2) + 3);
                    break;
                }
                case 3: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(3)));
                    set_frame_rnddur(a, x.b(ip + r, 4), at(1), at(2));
                    di = static_cast<std::uint16_t>(at(3) + 4);
                    break;
                }
                case 4: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(1)) << 1);
                    set_frame_dur(a, x.b(ip + r, 2), x.b(ip + r, 3));
                    di = static_cast<std::uint16_t>((at(1) << 1) + 2);
                    break;
                }
                case 5: {
                    const std::uint16_t r = static_cast<std::uint16_t>(pick(at(1)) * 3);
                    set_frame_rnddur(a, x.b(ip + r, 2), x.b(ip + r, 3), x.b(ip + r, 4));
                    di = static_cast<std::uint16_t>(at(1) * 3 + 2);
                    break;
                }
                default:
                    seq_end(a);
                    break;
                }
                advance(di);
                break;
            }
            default:
                seq_end(a);
                break;
            }
            break;
        }
        case 3:   // 0A64
        case 4: { // 0AB2: at the end on to state 5 (backward)
            const bool forward_only = x.b(a, 7) == 3;
            di = x.b(fs);
            si = frame_duration(a);
            const std::uint8_t i = x.b(a, 0xA);
            x.setb(a, 0xA, static_cast<std::uint8_t>(i + 1));
            const std::uint16_t idx = static_cast<std::uint16_t>(i * si);
            x.setb(a, 9, x.b(fs + idx, 1));
            if (x.b(a, 0xA) >= di) {
                if (forward_only)
                    finish();
                else
                    x.setb(a, 7, 5);
            }
            break;
        }
        case 5: {
            di = x.b(fs);
            si = frame_duration(a);
            const std::uint8_t i = static_cast<std::uint8_t>(x.b(a, 0xA) - 1);
            x.setb(a, 0xA, i);
            const std::uint16_t idx = static_cast<std::uint16_t>(i * si);
            x.setb(a, 9, x.b(fs + idx, 1));
            if (static_cast<std::int16_t>(idx) <= static_cast<std::int16_t>(si))
                finish();
            break;
        }
        case 6: {
            di = x.b(fs);
            si = frame_duration(a);
            const std::int16_t step = static_cast<std::int16_t>((rnd_between(-0xF, 0x1F) >> 4) | 1);
            const std::uint16_t old = x.b(a, 0xA);
            std::int16_t n = static_cast<std::int16_t>(step + old);
            if (n < 0)
                n = static_cast<std::int16_t>(di - 1);
            else if (n >= static_cast<std::int16_t>(di))
                n = 0;
            x.setb(a, 0xA, static_cast<std::uint8_t>(n));
            const std::uint16_t idx = static_cast<std::uint16_t>(old * si);
            x.setb(a, 9, x.b(fs + idx, 1));
            const std::uint8_t c = x.b(a, 0xB);
            x.setb(a, 0xB, static_cast<std::uint8_t>(c - 1));
            if (c <= 1)
                finish();
            break;
        }
        default:
            break;
        }
    } while (again != 0);
    if (x.b(a, 6) != 0 && check_trigger(a) != 0 &&
        static_cast<std::int16_t>(x.b(a, 0x11)) < static_cast<std::int16_t>(x.w(spr, 0x16)))
        x.setw(spr, 0x16, x.b(a, 0x11));
}

// orig: XP01 13F7:0C6B anis_step_linked(spr) – runs the ANIS object and takes over its frame
// (FFh hides the sprite).
void Xp01::Anim::step_linked(FarPtr spr)
{
    if (x.ptr(spr, 0x18).null())
        return;
    run(spr);
    const std::uint16_t f = x.b(x.ptr(spr, 0x18), 9);
    if (f == 0xFF) {
        if (!(x.b(spr, 2) & 2)) {
            x.sprite_mark_dirty(spr);
            x.setb(spr, 2, x.b(spr, 2) | 2);
        }
        return;
    }
    if ((x.b(spr, 2) & 2) || x.b(spr, 9) != f) {
        x.setb(spr, 2, x.b(spr, 2) & 0xFD);
        x.sprite_mark_dirty(spr);
    }
    x.setb(spr, 9, static_cast<std::uint8_t>(f));
    x.setw(spr, 0xA, static_cast<std::uint16_t>(x.w(spr, 0xC) + f));
}

// orig: XP01 13F7:0CF9 anis_step_parts(spr)
void Xp01::Anim::step_parts(FarPtr spr)
{
    if (x.ptr(spr, 0x18).null())
        return;
    run(spr);
    update_parts(x.ptr(spr, 0x18));
}

// Opcodes 00…18h (table DS:0514). Return value: 1 = execute the next opcode now.
std::uint16_t Xp01::Anim::op(std::uint8_t opc, FarPtr a, FarPtr ip)
{
    auto set_ip = [&](FarPtr p) { x.setptr(a, 0x68, p); };
    auto add_ip = [&](std::uint16_t n) {
        FarPtr p = x.ptr(a, 0x68);
        p.off = static_cast<std::uint16_t>(p.off + n);
        set_ip(p);
    };
    auto target = [&](std::uint16_t o) { return base() + x.w(ip, o); };
    auto skip_call = [&](FarPtr t) { // op 04/0F: a target that is an op 03 is entered behind it
        if (x.b(t) == 3)
            t.off = static_cast<std::uint16_t>(t.off + 3);
        return t;
    };
    FarPtr spr = x.ptr(a, 0x70);
    switch (opc) {
    case 0x00:
        return op_end(a);
    case 0x01:
        return op_return(a);
    case 0x02:
        return op_loop_end(a);
    case 0x03:
    case 0x0C:
        if (push_return(a) == 0)
            set_ip(target(1));
        else
            add_ip(3);
        return 1;
    case 0x04:
        if (push_return(a) != 0)
            set_ip(skip_call(target(1)));
        else
            add_ip(3);
        return 1;
    case 0x05:
        x.setb(a, 0x10, 0);
        add_ip(1);
        return 1;
    case 0x06:
        x.setb(a, 0x10, 1);
        add_ip(1);
        return 1;
    case 0x07:
        x.setb(a, 0x12, x.b(ip, 1));
        x.setb(a, 0x10, 2);
        add_ip(2);
        return 1;
    case 0x08:
        x.setptr(a, 0x12, ip + 1);
        x.setb(a, 0x10, 3);
        add_ip(static_cast<std::uint16_t>(x.b(ip, 1) + 2));
        return 1;
    case 0x09:
        x.setptr(a, 0x12, ip + 1);
        x.setb(a, 0x10, 4);
        add_ip(static_cast<std::uint16_t>((x.b(ip, 1) << 2) + 2));
        return 1;
    case 0x0A:
        x.setb(a, 0x11, x.b(ip, 1));
        add_ip(2);
        return 1;
    case 0x0B: // loop start {count, end offset}
        if (push_return(a) == 0) {
            set_ip(target(2));
        } else if (x.b(a, 0x16) >= 0x10) {
            x.setb(a, 0x17, static_cast<std::uint8_t>(x.b(a, 0x17) - 1));
            set_ip(target(2));
        } else {
            const std::uint8_t d = x.b(a, 0x16);
            x.setb(a, 0x16, static_cast<std::uint8_t>(d + 1));
            x.setb(a, static_cast<std::uint16_t>(0x58 + d), x.b(ip, 1));
            add_ip(4);
        }
        return 1;
    case 0x0D:
        set_ip(target(1));
        return 1;
    case 0x0E: {
        const std::uint16_t r = static_cast<std::uint16_t>(rnd_between(0, static_cast<std::int16_t>(x.b(ip, 1) - 1)) << 1);
        set_ip(base() + x.w(ip + r, 2));
        return 1;
    }
    case 0x0F:
        if (push_return(a) != 0) {
            const std::uint16_t r =
                static_cast<std::uint16_t>(rnd_between(0, static_cast<std::int16_t>(x.b(ip, 1) - 1)) << 1);
            set_ip(skip_call(base() + x.w(ip + r, 2)));
        } else {
            add_ip(static_cast<std::uint16_t>((x.b(ip, 1) << 1) + 2));
        }
        return 1;
    case 0x10:
        x.setb(a, 0xE, x.b(ip, 1));
        add_ip(2);
        return 1;
    case 0x11:
        x.setb(a, 0xC, x.b(ip, 1));
        x.setb(a, 0xD, x.b(ip, 2));
        add_ip(3);
        return 1;
    case 0x12: {
        const std::uint16_t py = x.w(spr, 6);
        move_sprite(a, static_cast<std::uint16_t>(x.w(ip, 1) + x.w(spr, 4)), py);
        add_ip(3);
        return 1;
    }
    case 0x13:
        move_sprite(a, x.w(spr, 4), static_cast<std::uint16_t>(x.w(spr, 6) + x.w(ip, 1)));
        add_ip(3);
        return 1;
    case 0x14:
        move_sprite(a, x.w(ip, 1), x.w(spr, 6));
        add_ip(3);
        return 1;
    case 0x15:
        move_sprite(a, x.w(spr, 4), x.w(ip, 1));
        add_ip(3);
        return 1;
    case 0x16:
        return op_zone(a, ip);
    case 0x17: // game event: callback DS:1F3E(sprite, value)
        x.ds.set16(0x1F3C, x.w(ip, 1));
        if (!x.ds.ptr(0x1F3E).null())
            x.far_call(x.ds.ptr(0x1F3E), {spr.off, spr.seg, x.ds.u16(0x1F3C)});
        add_ip(3);
        return 1;
    case 0x18: { // mirror (sprite flag 40h): 0 off, 1 on, 2 toggle
        std::uint16_t want;
        switch (x.b(ip, 1)) {
        case 0:
            want = 0;
            break;
        case 1:
            want = 0x40;
            break;
        case 2:
            want = static_cast<std::uint16_t>((x.b(spr, 2) & 0x40) ^ 0x40);
            break;
        default:
            add_ip(2);
            return 1;
        }
        if ((x.b(spr, 2) & 0x40) != want) {
            x.sprite_mark_dirty(spr);
            x.setb(spr, 2, x.b(spr, 2) ^ 0x40);
        }
        add_ip(2);
        return 1;
    }
    default:
        throw std::logic_error("anis: opcode out of table");
    }
}

// orig: XP01 13F7:0D37 ani_op_end – pending trigger sequence, else idle: sprite waits F0h.
std::uint16_t Xp01::Anim::op_end(FarPtr a)
{
    if (x.b(a, 6) != 0) {
        // A pending sequence that does not exist recurses op_end → start_sequence → op_end
        // without end in the original (stack overflow); the port stops with an error instead.
        if (++x.anis_end_depth > 64)
            throw std::logic_error("ANIS: pending sequence does not exist (endless recursion in the original)");
        start_sequence(a, static_cast<std::uint16_t>(x.b(a, 6) - 1));
        --x.anis_end_depth;
        return 0;
    }
    x.setb(a, 0x16, 0);
    x.setb(a, 0x17, 0);
    x.setb(a, 0x10, x.b(a, 0x10) & 0x7F);
    x.setb(a, 7, 0);
    x.setw(x.ptr(a, 0x70), 0x16, 0xF0);
    return 0;
}

// orig: XP01 13F7:0D7D ani_op_return (01) – pops the call stack +17/+18; continues according
// to the opcode at the saved position (table CS:0E4C): 03/0C → its target, 04 → behind it,
// 0B → loop depth − 1, its end offset; 0F → behind the table; anything else ends.
std::uint16_t Xp01::Anim::op_return(FarPtr a)
{
    std::int16_t cx = x.b(a, 0x17);
    if (cx-- <= 0)
        return op_end(a);
    const FarPtr p = base() + x.w(a, static_cast<std::uint16_t>(0x18 + (cx << 1)));
    switch (x.b(p)) {
    case 0x03:
    case 0x0C:
        x.setptr(a, 0x68, base() + x.w(p, 1));
        break;
    case 0x04:
        x.setptr(a, 0x68, p + 3);
        break;
    case 0x0B:
        x.setb(a, 0x16, static_cast<std::uint8_t>(x.b(a, 0x16) - 1));
        x.setptr(a, 0x68, base() + x.w(p, 2));
        break;
    case 0x0F:
        x.setptr(a, 0x68, p + static_cast<std::uint16_t>((x.b(p, 1) << 1) + 2));
        break;
    default:
        op_end(a);
        return 0;
    }
    x.setb(a, 0x17, static_cast<std::uint8_t>(cx));
    return 1;
}

// orig: XP01 13F7:0E66 (opcode 02, loop end) – like 01, but a loop (0B) counts down its
// counter +58[depth−1]: not yet 0 → back to the loop body (entry stays on the stack).
std::uint16_t Xp01::Anim::op_loop_end(FarPtr a)
{
    std::int16_t cx = x.b(a, 0x17);
    if (cx-- <= 0)
        return op_end(a);
    const FarPtr p = base() + x.w(a, static_cast<std::uint16_t>(0x18 + (cx << 1)));
    switch (x.b(p)) {
    case 0x03:
        x.setptr(a, 0x68, base() + x.w(p, 1));
        break;
    case 0x04:
        x.setptr(a, 0x68, p + 3);
        break;
    case 0x0B: {
        const std::uint16_t d = static_cast<std::uint16_t>(x.b(a, 0x16) - 1);
        const std::uint8_t c = static_cast<std::uint8_t>(x.b(a, static_cast<std::uint16_t>(0x58 + d)) - 1);
        x.setb(a, static_cast<std::uint16_t>(0x58 + d), c);
        if (c != 0) {
            x.setptr(a, 0x68, p + 4);
            return 1;
        }
        x.setb(a, 0x16, static_cast<std::uint8_t>(d));
        x.setptr(a, 0x68, base() + x.w(p, 2));
        break;
    }
    case 0x0C:
        x.setptr(a, 0x68, p + 3);
        return 1;
    case 0x0F:
        x.setptr(a, 0x68, p + static_cast<std::uint16_t>((x.b(p, 1) << 1) + 2));
        break;
    default:
        op_end(a);
        return 0;
    }
    x.setb(a, 0x17, static_cast<std::uint8_t>(cx));
    return 1;
}

// orig: XP01 13F7:13A3 ani_op_zone (16) {dx, dy, w, h} – the MBX zone (*DS:2D04: +0 list of
// 2Eh entries, +6 count) whose code +10 & 80FFh equals sprite id +13 | 8000h gets the
// sprite rectangle (offset by dx/dy; w/h 0 = image size); then the cursor shape is updated.
std::uint16_t Xp01::Anim::op_zone(FarPtr a, FarPtr ip)
{
    if (x.w(a) != 0)
        update_parts(a);
    FarPtr p = ip + 1;
    const FarPtr spr = x.ptr(a, 0x70);
    const std::uint16_t key = static_cast<std::uint16_t>(x.b(spr, 0x13) | 0x8000);
    if (!x.ds.ptr(0x2D04).null()) {
        const FarPtr mbx = x.ds.ptr(0x2D04);
        std::uint16_t cx = x.w(mbx, 6);
        FarPtr e = x.ptr(mbx, 0);
        while (cx-- != 0) {
            if ((x.w(e, 0x10) & 0x80FF) == key) {
                std::int16_t si = static_cast<std::int16_t>(x.w(spr, 4) + x.w(p, 0));
                std::int16_t di = static_cast<std::int16_t>(x.w(spr, 6) + x.w(p, 2));
                std::uint16_t zw = x.w(p, 4), zh = x.w(p, 6);
                std::int16_t sw, sh;
                sprite_extent(spr, sw, sh);
                switch (x.b(spr, 3)) {
                case 1:
                    si = static_cast<std::int16_t>(si - (sw >> 1));
                    di = static_cast<std::int16_t>(di - (sh >> 1));
                    break;
                case 2:
                    si = static_cast<std::int16_t>(si - (sw >> 1));
                    di = static_cast<std::int16_t>(di - sh);
                    break;
                default:
                    break;
                }
                if (zw == 0)
                    zw = static_cast<std::uint16_t>(sw);
                if (zh == 0)
                    zh = static_cast<std::uint16_t>(sh);
                x.setw(e, 8, static_cast<std::uint16_t>(si));
                x.setw(e, 0xA, static_cast<std::uint16_t>(di));
                x.setw(e, 0xC, zw);
                x.setw(e, 0xE, zh);
                x.cursor_refresh_shape();
                break;
            }
            e.off = static_cast<std::uint16_t>(e.off + 0x2E);
        }
    }
    FarPtr n = x.ptr(a, 0x68);
    n.off = static_cast<std::uint16_t>(n.off + 9);
    x.setptr(a, 0x68, n);
    return 1;
}

// orig: XP01 13F7:166E ani_set_frame_dur
void Xp01::Anim::set_frame_dur(FarPtr a, std::uint8_t f, std::uint16_t d)
{
    x.setb(a, 9, f);
    FarPtr spr = x.ptr(a, 0x70);
    x.setw(spr, 0x16, static_cast<std::uint16_t>(x.w(spr, 0x16) + d));
}

// orig: XP01 13F7:1688 ani_set_frame_rnddur
void Xp01::Anim::set_frame_rnddur(FarPtr a, std::uint8_t f, std::uint16_t lo, std::uint16_t hi)
{
    x.setb(a, 9, f);
    x.dbg_ani = a; // frame comparison (BIFI_FRAMELOG_RNG): which ANI object draws
    const std::int16_t d = rnd_between(static_cast<std::int16_t>(lo), static_cast<std::int16_t>(hi));
    FarPtr spr = x.ptr(a, 0x70);
    x.setw(spr, 0x16, static_cast<std::uint16_t>(x.w(spr, 0x16) + d));
}

// orig: XP01 13F7:16AE ani_frame_duration – wait of the current list entry by mode +08
// (table CS:1792): 0 +0E, 1 random +0C…+0D, 2 list[−1], 3 random list[−2]…list[−1],
// 4 pairs {frame, wait}, 5 triples {frame, min, max}; returns the entry size (1/2/3).
std::uint16_t Xp01::Anim::frame_duration(FarPtr a)
{
    std::uint16_t si = 1, dx;
    const FarPtr fs = x.ptr(a, 0x6C);
    x.dbg_ani = a; // frame comparison (BIFI_FRAMELOG_RNG): which ANI object draws
    switch (x.b(a, 8)) {
    case 0:
        dx = x.b(a, 0xE);
        break;
    case 1:
        dx = static_cast<std::uint16_t>(rnd_between(x.b(a, 0xC), x.b(a, 0xD)));
        break;
    case 2:
        dx = x.b(fs + 0xFFFF);
        break;
    case 3:
        dx = static_cast<std::uint16_t>(rnd_between(x.b(fs + 0xFFFE), x.b(fs + 0xFFFF)));
        break;
    case 4:
        dx = x.b(fs + static_cast<std::uint16_t>(x.b(a, 0xA) << 1), 2);
        si = 2;
        break;
    case 5: {
        const std::uint16_t s = static_cast<std::uint16_t>(x.b(a, 0xA) * 3);
        dx = static_cast<std::uint16_t>(rnd_between(x.b(fs + s, 2), x.b(fs + s, 3)));
        si = 3;
        break;
    }
    default:
        seq_end(a);
        return 1;
    }
    FarPtr spr = x.ptr(a, 0x70);
    x.setw(spr, 0x16, static_cast<std::uint16_t>(x.w(spr, 0x16) + dx));
    return si;
}

// orig: XP01 13F7:179E ani_start_frameseq(a, state) – mode = opcode & 7; the list starts
// behind the opcode (mode 2: + one wait byte, 3: + two); modes 6/7 end the sequence.
void Xp01::Anim::start_frameseq(FarPtr a, std::uint8_t state)
{
    const FarPtr ip = x.ptr(a, 0x68);
    x.setb(a, 7, state);
    const std::uint8_t m = x.b(ip) & 7;
    x.setb(a, 8, m);
    switch (m) {
    case 2:
        x.setptr(a, 0x6C, ip + 2);
        break;
    case 3:
        x.setptr(a, 0x6C, ip + 3);
        break;
    case 6:
    case 7:
        seq_end(a);
        break;
    default:
        x.setptr(a, 0x6C, ip + 1);
        break;
    }
}

// orig: XP01 13F7:181E rnd_between(a, b) – a if a >= b (signed), else a + rnd_range(0, b − a).
std::int16_t Xp01::Anim::rnd_between(std::int16_t a, std::int16_t b)
{
    if (a >= b)
        return a;
    return static_cast<std::int16_t>(x.rnd_range(0, static_cast<std::uint16_t>(b - a)) + a);
}

// orig: XP01 13F7:1844 ani_push_return – saves the IP (relative to DS:1D32), max. 20h deep.
std::uint16_t Xp01::Anim::push_return(FarPtr a)
{
    const std::uint8_t d = x.b(a, 0x17);
    if (d >= 0x20)
        return 0;
    x.setw(a, static_cast<std::uint16_t>(0x18 + (d << 1)),
           static_cast<std::uint16_t>(x.ptr(a, 0x68).off - x.ds.u16(0x1D32)));
    x.setb(a, 0x17, static_cast<std::uint8_t>(d + 1));
    return 1;
}

// orig: XP01 13F7:187F ani_move_sprite(a, x, y)
void Xp01::Anim::move_sprite(FarPtr a, std::uint16_t px, std::uint16_t py)
{
    const FarPtr spr = x.ptr(a, 0x70);
    x.sprite_mark_dirty(spr);
    x.setw(spr, 4, px);
    x.setw(spr, 6, py);
    x.sprite_mark_dirty(spr);
    if (x.w(a) != 0)
        update_parts(a);
}

// orig: XP01 13F7:18CE anis_update_parts(a) – composite sprites: part list at base + a[+00]
// {+0 next, +2 kind (low byte) / 100h = per-frame entries, +6 far sprite, +A dx, +C dy,
// +E frame per ANIS frame | +A + 8·f {kind, frame, dx, dy}}. The main part (kind 0) gives the
// frame of the ANIS sprite; the others are stacked relative to it (kinds 1…6).
void Xp01::Anim::update_parts(FarPtr a)
{
    select_base(a);
    FarPtr spr = x.ptr(a, 0x70);
    std::uint16_t cx = x.w(a);
    if (cx == 0) {
        x.setb(spr, 9, x.b(a, 9));
        x.setw(spr, 0xA, static_cast<std::uint16_t>(x.w(spr, 0xC) + x.b(spr, 9)));
        return;
    }
    const std::uint16_t f = x.b(a, 9);
    if (f == 0xFF) {
        do {
            const FarPtr part = base() + cx;
            const FarPtr ps = x.ptr(part, 6);
            if (!ps.null() && !(x.b(ps, 2) & 2)) {
                x.sprite_mark_dirty(ps);
                x.setb(ps, 2, x.b(ps, 2) | 2);
            }
            cx = x.w(part);
        } while (cx != 0);
        return;
    }
    std::int16_t pf = 0xFF; // [bp-10h]
    cx = x.w(a);
    do {
        const FarPtr part = base() + cx;
        const std::uint16_t t = x.w(part, 2);
        if (t == 0) {
            pf = x.b(part + f, 0xE);
            cx = 0;
        } else if (t == 0x100) {
            pf = x.b(part + static_cast<std::uint16_t>(f << 3), 0xB);
            cx = 0;
        } else {
            cx = x.w(part);
        }
    } while (cx != 0);
    const std::int16_t sx = static_cast<std::int16_t>(x.w(spr, 4));
    std::int16_t sy = static_cast<std::int16_t>(x.w(spr, 6));
    std::int16_t top, top2, bottom, bottom2; // [bp-8], [bp-0Ah], [bp-0Ch], [bp-0Eh]
    if (pf < 0xFF) {
        if (x.b(spr, 9) != pf || (x.b(spr, 2) & 2)) {
            x.setb(spr, 2, x.b(spr, 2) & 0xFD);
            x.sprite_mark_dirty(spr);
        }
        x.setb(spr, 9, static_cast<std::uint8_t>(pf));
        x.setw(spr, 0xA, static_cast<std::uint16_t>(x.w(spr, 0xC) + pf));
        FarPtr tbl = x.ds.ptr(static_cast<std::uint16_t>(0x2D24 + (x.b(spr, 8) << 2)));
        FarPtr img = x.ptr(tbl, static_cast<std::uint16_t>(x.w(spr, 0xA) << 2));
        const std::int16_t iw = static_cast<std::int16_t>(x.w(img)), ih = static_cast<std::int16_t>(x.w(img, 2));
        std::int16_t px = sx;
        switch (x.b(spr, 3)) {
        case 1:
            px = static_cast<std::int16_t>(px - (iw >> 1));
            sy = static_cast<std::int16_t>(sy - (ih >> 1));
            break;
        case 2:
            px = static_cast<std::int16_t>(px - (iw >> 1));
            sy = static_cast<std::int16_t>(sy - ih);
            break;
        default:
            break;
        }
        top = top2 = sy;
        x.parts_x = px;
        x.dirty_mark(px, sy, static_cast<std::int16_t>(iw + 1), static_cast<std::int16_t>(ih + 1));
        bottom = bottom2 = static_cast<std::int16_t>(sy + ih);
    } else {
        if (!(x.b(spr, 2) & 2)) {
            x.sprite_mark_dirty(spr);
            x.setb(spr, 2, x.b(spr, 2) | 2);
        }
        // UNVERIFIED: [bp-6] (x) is not set on this path in the original (stale stack); the
        // port keeps the value of the last call.
        top = top2 = bottom = bottom2 = sy;
    }
    const std::int16_t bx6 = x.parts_x;
    // UNVERIFIED: kind/dx/si of a part that is neither 0 nor 100h type are those of the
    // previous part (stale locals); before the first one they are stale stack values.
    std::uint16_t& kind = x.parts_kind;
    std::int16_t& px = x.parts_px;
    std::int16_t& si = x.parts_si;
    cx = x.w(a);
    do {
        const FarPtr part = base() + cx;
        const FarPtr ps = x.ptr(part, 6);
        if (!ps.null()) {
            const std::uint16_t t = x.w(part, 2) & 0xFF00;
            if (t == 0) {
                kind = x.w(part, 2) & 0xFF;
                pf = x.b(part + f, 0xE);
                px = static_cast<std::int16_t>(x.w(part, 0xA) + bx6);
                si = static_cast<std::int16_t>(x.w(part, 0xC));
            } else if (t == 0x100) {
                const FarPtr e = part + static_cast<std::uint16_t>((f << 3) + 0xA);
                kind = x.b(e);
                pf = x.b(e, 1);
                px = static_cast<std::int16_t>(x.w(e, 2) + bx6);
                si = static_cast<std::int16_t>(x.w(e, 4));
            }
            const std::uint16_t frm = pf < 0xFF ? static_cast<std::uint16_t>(x.w(ps, 0xC) + pf) : x.w(ps, 0xA);
            FarPtr tbl = x.ds.ptr(static_cast<std::uint16_t>(0x2D24 + (x.b(ps, 8) << 2)));
            FarPtr img = x.ptr(tbl, static_cast<std::uint16_t>(frm << 2));
            const std::int16_t di = static_cast<std::int16_t>(x.w(img, 2));
            bool skip = false;
            switch (kind) {
            case 0:
                skip = true;
                break;
            case 1: // below the stack
                si = static_cast<std::int16_t>(si + bottom);
                bottom = static_cast<std::int16_t>(bottom + di);
                break;
            case 2: // below the main part
                si = static_cast<std::int16_t>(si + bottom2);
                if (static_cast<std::int16_t>(si + di) > bottom)
                    bottom = static_cast<std::int16_t>(si + di);
                break;
            case 3: // above the stack
                si = static_cast<std::int16_t>(si + top - di);
                top = si;
                break;
            case 4: // above the main part
                si = static_cast<std::int16_t>(si + top2 - di);
                if (top > si)
                    top = si;
                break;
            case 5:
                si = static_cast<std::int16_t>(si + top2);
                break;
            case 6: // absolute x
                px = static_cast<std::int16_t>(px - bx6);
                break;
            default:
                break;
            }
            if (!skip) {
                if (pf < 0xFF) {
                    if (x.w(ps, 0xA) != frm || x.w(ps, 4) != static_cast<std::uint16_t>(px) ||
                        x.w(ps, 6) != static_cast<std::uint16_t>(si) || (x.b(ps, 2) & 2)) {
                        x.setb(ps, 2, x.b(ps, 2) & 0xFD);
                        x.sprite_mark_dirty(ps);
                        x.setw(ps, 0xA, frm);
                        x.setw(ps, 4, static_cast<std::uint16_t>(px));
                        x.setw(ps, 6, static_cast<std::uint16_t>(si));
                    }
                } else if (!(x.b(ps, 2) & 2)) {
                    x.sprite_mark_dirty(ps);
                    x.setb(ps, 2, x.b(ps, 2) | 2);
                }
            }
        }
        cx = x.w(part);
    } while (cx != 0);
}

// orig: XP01 13F7:1CF9 sprite_play_seq(spr, seq) – only sprite modes 7/8/9 (ANIS). A hidden
// sprite is shown with frame FFh; an idle object starts the sequence at once (wait 0),
// otherwise it becomes the pending trigger sequence (priority +11 may shorten the wait).
void Xp01::sprite_play_seq(FarPtr spr, std::uint16_t seq)
{
    if (replay)
        replay->trace("sprite_play_seq", spr.off, spr.seg, seq);
    if (spr.null())
        return;
    const std::uint8_t m = b(spr, 0x12);
    if (m != 7 && m != 8 && m != 9)
        return;
    Anim an(*this);
    const FarPtr a = ptr(spr, 0x18);
    if (!(b(spr, 2) & 1)) {
        setb(spr, 2, b(spr, 2) | 3);
        setw(spr, 0x16, 0);
        setb(a, 9, 0xFF);
    }
    if (b(a, 7) == 0) {
        an.start_sequence(a, seq);
        setw(spr, 0x16, 0);
        return;
    }
    setb(a, 6, static_cast<std::uint8_t>(seq + 1));
    if (an.check_trigger(a) != 0 && static_cast<std::int16_t>(b(a, 0x11)) < static_cast<std::int16_t>(w(spr, 0x16)))
        setw(spr, 0x16, b(a, 0x11));
}

// orig: XP01 13F7:1DAE sprite_play_seq_any(spr, seq) – also mode 0 (bound to its ANIS object
// by ani_find_for_sprite) and 0Ah; returns the start result (pending: seq + 1).
std::uint16_t Xp01::sprite_play_seq_any(FarPtr spr, std::uint16_t seq)
{
    if (replay)
        replay->trace("sprite_play_seq_any", spr.off, spr.seg, seq);
    if (spr.null())
        return 0;
    const std::uint8_t m = b(spr, 0x12);
    if (m == 0) {
        if (ani_find_for_sprite(spr) == 0)
            return 0;
    } else if (m != 0xA) {
        return 0;
    }
    Anim an(*this);
    const FarPtr a = ptr(spr, 0x18);
    std::uint16_t si;
    if (b(a, 7) == 0) {
        si = an.start_sequence(a, seq);
        setw(spr, 0x16, 0);
        return si;
    }
    setb(a, 6, static_cast<std::uint8_t>(seq + 1));
    si = b(a, 6);
    if (an.check_trigger(a) != 0 && static_cast<std::int16_t>(b(a, 0x11)) < static_cast<std::int16_t>(w(spr, 0x16)))
        setw(spr, 0x16, b(a, 0x11));
    return si;
}

// orig: XP01 15DC:0AE9 actor_sync_step(spr) – position and scale from the actor's walk graph
// (*spr+24: +28 x, +2A y, +2C scale); footstep sounds at walk frames 1 and 4. Original quirk:
// +10 (vertical scale) gets the same value as +0E.
void Xp01::actor_sync_step(FarPtr spr)
{
    ds.set_ptr(0x1D3E, ptr(spr, 0x24));
    const FarPtr g = ds.ptr(0x1D3E);
    setw(spr, 4, w(g, 0x28));
    setw(spr, 6, w(g, 0x2A));
    const std::uint16_t sc = w(g, 0x2C);
    setw(spr, 0xE, sc);
    setw(spr, 0x10, sc);
    switch (b(spr, 9)) {
    case 1:
        sfx_play_id(0);
        break;
    case 4:
        sfx_play_id(1);
        break;
    default:
        break;
    }
}

// orig: XP01 19B6:184D sfx_play_id(id) – sound DS:1F4A[id] (far pointers).
void Xp01::sfx_play_id(std::uint16_t id)
{
    snd_play_sfx(ds.ptr(static_cast<std::uint16_t>(0x1F4A + (id << 2))), 0, 0);
}

// orig: XP01 303D:0024 rnd_range(lo, hi) – state at 303D:0002 (core::GameRng arithmetic).
std::uint16_t Xp01::rnd_range(std::uint16_t lo, std::uint16_t hi)
{
    const std::uint16_t cs = core::ghidra_seg(0x303D);
    if (replay)
        replay->on_rnd(lo, hi, dbg_ani);
    dbg_ani = {};
    core::GameRng r;
    r.seed(mem.u16(cs, 2) | static_cast<std::uint32_t>(mem.u16(cs, 4)) << 16);
    const std::uint16_t v = r.range(lo, hi);
    mem.set16(cs, 2, static_cast<std::uint16_t>(r.state()));
    mem.set16(cs, 4, static_cast<std::uint16_t>(r.state() >> 16));
    return v;
}

// orig: XP01 303D:0006 rnd_seed(s) – returns the previous state.
std::uint32_t Xp01::rnd_seed(std::uint32_t s)
{
    const std::uint16_t cs = core::ghidra_seg(0x303D);
    const std::uint32_t old = mem.u16(cs, 2) | static_cast<std::uint32_t>(mem.u16(cs, 4)) << 16;
    mem.set16(cs, 2, static_cast<std::uint16_t>(s));
    mem.set16(cs, 4, static_cast<std::uint16_t>(s >> 16));
    return old;
}

} // namespace bifi::engine
