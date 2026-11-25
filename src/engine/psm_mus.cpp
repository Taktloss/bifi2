// Bi-Fi 2 source port – PSMDRV.DAT module 5 "MUS 1.00" (PSM 2.00, N. Schmidt & J. Heß): FM
// music player for OPL2/OPL3. Ported 1:1 on the module's memory (all state at the original
// offsets of the module segment). Doc: docs/modules/sound.md.
// Addresses: "MUS XXXX" = offset in the unpacked module (its own segment after linking).
// Shared by XP00 and XP01 (engine::Program): both load the same PSMDRV.DAT.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

#include <stdexcept>

namespace bifi::engine {

namespace {

constexpr std::uint16_t kShadow = 0x05C4; // 256 register shadows
constexpr std::uint16_t kModOp = 0x06C4;  // modulator operator offset per channel
constexpr std::uint16_t kCarOp = 0x06CD;  // carrier operator offset per channel
constexpr std::uint16_t kFreqTab = 0x06D6;
constexpr std::uint16_t kTrack = 0x0796;  // track pointer per channel (0 = ended)
constexpr std::uint16_t kNext = 0x07A8;   // next event row per channel

struct Mus {
    Program& x;
    std::uint16_t c;
    using R = Program::DrvRegs;

    std::uint8_t b(std::uint16_t o) const { return x.mem.u8(c, o); }
    std::uint16_t w(std::uint16_t o) const { return x.mem.u16(c, o); }
    void sb(std::uint16_t o, std::uint8_t v) { x.mem.set8(c, o, v); }
    void sw(std::uint16_t o, std::uint16_t v) { x.mem.set16(c, o, v); }
    std::uint8_t shadow(unsigned reg) const { return b(static_cast<std::uint16_t>(kShadow + reg)); }
    // song data (DS = song segment CS:0276)
    std::uint16_t song_seg() const { return w(0x0276); }
    std::uint8_t lodsb(std::uint16_t& si) const { return x.mem.u8(song_seg(), si++); }
    std::uint16_t lodsw(std::uint16_t& si) const
    {
        const std::uint16_t v = x.mem.u16(song_seg(), si);
        si = static_cast<std::uint16_t>(si + 2);
        return v;
    }

    void out(std::uint8_t reg, std::uint8_t val)
    {
        if (x.hw_opl_write)
            x.hw_opl_write(w(0x0580), reg, val);
    }
    // MUS 07EC: shadow = value, port output unless only seeking (CS:027E)
    void wr(unsigned reg, std::uint8_t val)
    {
        sb(static_cast<std::uint16_t>(kShadow + (reg & 0xFF)), val);
        if (b(0x027E) == 0)
            out(static_cast<std::uint8_t>(reg), val);
    }
    // MUS 07DF: write only a changed value; returns the carry of "cmp value, shadow".
    bool wr_changed(unsigned reg, std::uint8_t val)
    {
        const std::uint8_t s = shadow(reg & 0xFF);
        if (val == s)
            return false;
        wr(reg, val);
        return val < s;
    }
    void wr_if_diff(unsigned reg, std::uint8_t val)
    {
        if (shadow(reg & 0xFF) != val)
            wr(reg, val);
    }
    // MUS 0817: shadow value to the port (also while seeking)
    void put(unsigned reg) { out(static_cast<std::uint8_t>(reg), shadow(reg)); }

    void callback(R& r) { x.drv_far_call(x.mem.ptr(c, 0x027A), r); }
    // callback with BX = fn, AX = ax, CX = cx; returns AX
    std::uint16_t call_back(std::uint16_t fn, std::uint16_t ax, std::uint16_t cx = 0)
    {
        R r;
        r.ax = ax;
        r.bx = fn;
        r.cx = cx;
        callback(r);
        return r.ax;
    }
    std::uint16_t seek_flag_ax() const
    {
        return static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(b(0x027E))));
    }

    // MUS 0E58: tick rate from tempo factor `ax` and song tempo CS:058A; new rate → timer.
    void set_rate(std::uint16_t ax)
    {
        const std::uint16_t r = rate(ax, w(0x058A));
        if (w(0x0270) == r)
            return;
        sw(0x0270, r);
        x.tdrv_set_periodic_stack({0x0A71, c}, r);
    }
    static std::uint16_t rate(std::uint16_t a, std::uint16_t b)
    {
        std::uint32_t p = static_cast<std::uint32_t>(a) * b + 0x80;
        std::uint16_t v = static_cast<std::uint16_t>(p >> 8);
        if (p >> 24)
            v = 0xFFFF;
        return v < 0x200 ? 0x200 : v;
    }

    // F-number times pitch factor CS:0268 (MUS 09F0…0A36 and 0EB7…0EFB): `ax` = frequency
    // word (A0h low, B0h high), `keyon` = key-on bit (20h) for B0h.
    std::uint16_t scale(std::uint16_t ax, std::uint8_t block, std::uint8_t keyon) const
    {
        std::uint8_t cl = block;
        ax &= 0x03FF;
        const std::uint32_t p = static_cast<std::uint32_t>(ax) * w(0x0268);
        std::uint16_t lo = static_cast<std::uint16_t>(p), dx = static_cast<std::uint16_t>(p >> 16);
        std::uint8_t dl = static_cast<std::uint8_t>(dx);
        if (dl > 3) {
            do {
                if (cl == 0x1C)
                    return static_cast<std::uint16_t>(0x1FFE | keyon << 8);
                cl = static_cast<std::uint8_t>(cl + 4);
                const bool c0 = dx & 1;
                dx = static_cast<std::uint16_t>(dx >> 1);
                lo = static_cast<std::uint16_t>(lo >> 1 | (c0 ? 0x8000 : 0));
                dl = static_cast<std::uint8_t>(dx);
            } while (dl > 3);
        } else if (dl == 0 && !(lo & 0x8000)) {
            while (cl != 0) {
                cl = static_cast<std::uint8_t>(cl - 4);
                lo = static_cast<std::uint16_t>(lo << 1);
                if (lo & 0x8000)
                    break;
            }
        }
        const auto al = static_cast<std::uint8_t>(lo >> 8);
        const auto ah = static_cast<std::uint8_t>(dl | cl | keyon);
        return static_cast<std::uint16_t>(al | ah << 8);
    }

    // MUS 0868: track k ends (bx = 2k); key-off if on. Returns the carry left by 07DF.
    bool end_track(std::uint16_t bx)
    {
        sw(static_cast<std::uint16_t>(kTrack + bx), 0);
        sw(static_cast<std::uint16_t>(kNext + bx), 0);
        const unsigned reg = 0xB0 + (bx >> 1);
        const std::uint8_t ah = shadow(reg);
        if (!(ah & 0x20))
            return false;
        return wr_changed(reg, static_cast<std::uint8_t>(ah & 0x1F));
    }

    // MUS 0890: event `al` for channel bx/2, data at si. Returns true (carry) on an error.
    bool event(std::uint8_t al, std::uint16_t& si, std::uint16_t bx)
    {
        const unsigned k = bx >> 1;
        if (al & 0x01) { // instrument
            std::uint16_t p = static_cast<std::uint16_t>(lodsw(si) + w(0x0274) + 1);
            unsigned di = b(static_cast<std::uint16_t>(kModOp + k));
            wr_if_diff(0xC0 + k, lodsb(p));
            for (unsigned r : {0x20u, 0x40u, 0x60u, 0x80u, 0xE0u})
                wr_if_diff(di + r, lodsb(p));
            di = b(static_cast<std::uint16_t>(kCarOp + k));
            wr_if_diff(di + 0x20, lodsb(p));
            const std::uint8_t v = lodsb(p);
            sw(static_cast<std::uint16_t>(0x059E + bx), static_cast<std::uint16_t>(((v << 8) & 0xC000) | ((v & 0x3F) ^ 0x3F)));
            for (unsigned r : {0x60u, 0x80u, 0xE0u})
                wr_if_diff(di + r, lodsb(p));
            al &= 0xFE;
            if (al == 0)
                return false;
        }
        if (al & 0x02) { // note level
            const std::uint8_t v = lodsb(si);
            sw(static_cast<std::uint16_t>(0x059E + bx), static_cast<std::uint16_t>(((v << 8) & 0xC000) | ((v & 0x3F) ^ 0x3F)));
            al &= 0xFD;
            if (al == 0)
                return false;
        }
        if (al & 0x04) { // key off
            const unsigned reg = 0xB0 + k;
            const std::uint8_t s = shadow(reg);
            if (s & 0x20)
                wr(reg, static_cast<std::uint8_t>(s & 0xDF));
            al &= 0xFB;
            if (al == 0)
                return false;
        }
        if (al & 0x38) { // frequency / key on
            const std::uint8_t dl = al;
            std::uint8_t ch = shadow(0xB0 + k);
            std::uint16_t ax;
            if (dl & 0x08) {
                const std::uint8_t n = lodsb(si);
                ax = w(static_cast<std::uint16_t>(kFreqTab + n));
                const auto on = static_cast<std::uint8_t>((ch | dl) & 0x20);
                ax = static_cast<std::uint16_t>(ax | on << 8);
            } else {
                ax = w(static_cast<std::uint16_t>(0x05B2 + bx));
                if (dl & 0x10)
                    ax = lodsw(si);
                ch = static_cast<std::uint8_t>((ch | dl) & 0x20);
                ax = static_cast<std::uint16_t>(ax | ch << 8);
            }
            sw(static_cast<std::uint16_t>(0x05B2 + bx), ax);
            if (w(0x0268) != 0x100) {
                const auto ah = static_cast<std::uint8_t>(ax >> 8);
                ax = scale(ax, static_cast<std::uint8_t>(ah & 0x1C), static_cast<std::uint8_t>(ah & 0x20));
            }
            wr_if_diff(0xA0 + k, static_cast<std::uint8_t>(ax));
            wr_if_diff(0xB0 + k, static_cast<std::uint8_t>(ax >> 8));
            al &= 0xC7;
            if (al == 0)
                return false;
        }
        if (al == 0x40) { // tempo
            sw(0x058A, lodsw(si));
            set_rate(w(0x0266));
            return false;
        }
        return true;
    }

    // MUS 0CB4: start the song at si (DS = song segment); the flags of the caller are kept.
    void start(std::uint16_t si)
    {
        const std::uint16_t dx = si;
        si = static_cast<std::uint16_t>(si + 4);
        const std::uint8_t div = lodsb(si);
        sb(0x05B0, div);
        sb(0x05B1, static_cast<std::uint8_t>(div - 1));
        sw(0x026E, 0);
        sw(0x058A, lodsw(si));
        std::uint16_t cx = w(0x0582);
        if (cx != 8) {
            R r;
            r.ax = 0;
            r.cx = cx;
            r.dx = w(0x0580);
            r.bx = 0x105;
            x.psm_service(r);
            if (static_cast<std::uint8_t>(r.ax) != 0) {
                cx = r.cx;
            } else {
                r.bx = 0x103;
                x.psm_service(r);
                cx = 8;
                sw(0x0582, 8);
                sb(0x0584, 1);
            }
        }
        ++cx;
        sw(0x07A6, 0);
        std::uint16_t di = kTrack;
        for (; cx != 0; --cx) {
            std::uint16_t a = lodsw(si);
            if (a != 0)
                a = static_cast<std::uint16_t>(a + dx);
            sw(di, a);
            di = static_cast<std::uint16_t>(di + 2);
        }
        for (std::uint16_t i = 0; i < 9; ++i)
            sw(static_cast<std::uint16_t>(kNext + 2 * i), 0);
        sw(0x0270, rate(w(0x058A), w(0x0266)));
        const std::uint8_t opl3 = b(0x0584);
        sb(0x0584, 0);
        if (opl3 != 0) {
            for (unsigned reg : {0x32u, 0x35u, 0x52u, 0x55u, 0x72u, 0x75u, 0x92u, 0x95u, 0xA8u}) // channel 8
                put(reg);
            sb(kShadow + 0xB8, 0x1F);
            for (unsigned reg : {0xB8u, 0xC8u, 0xF2u, 0xF5u})
                put(reg);
        }
        sw(0x0278, call_back(2, seek_flag_ax(), w(0x0280)));
        if (b(0x027E) == 0)
            x.tdrv_set_periodic_stack({0x0A71, c}, w(0x0270));
        else
            x.tdrv_set_periodic_stack({0, 0}, 0);
    }

    // MUS 0DE2: stop – periodic call off, key-off and fastest release on all channels.
    void stop()
    {
        sw(0x0278, 0);
        sw(0x026A, 0);
        x.tdrv_set_periodic_stack({0, 0}, 0);
        for (auto k = static_cast<std::int16_t>(w(0x0582)); k >= 0; --k) {
            const std::uint8_t s = shadow(0xB0 + static_cast<unsigned>(k));
            if (s & 0x20)
                wr_changed(0xB0 + static_cast<unsigned>(k), static_cast<std::uint8_t>(s ^ 0x20));
            wr_changed(0x80 + static_cast<unsigned>(b(static_cast<std::uint16_t>(kCarOp + k))), 0x0F);
            wr_changed(0x80 + static_cast<unsigned>(b(static_cast<std::uint16_t>(kModOp + k))), 0x0F);
        }
        call_back(0, 0x0F0F); // UNVERIFIED: AX/CX at this call (unused by the known callbacks)
    }

    // MUS 0E3B: "PLX\0" header check; stores divider and tempo. False (ZF) if no song/tempo 0.
    bool check(FarPtr song)
    {
        if (x.mem.u16(song.seg, song.off) != 0x4C50 || x.mem.u16(song.seg, static_cast<std::uint16_t>(song.off + 2)) != 0x0058)
            return false;
        sb(0x05B0, x.mem.u8(song.seg, static_cast<std::uint16_t>(song.off + 4)));
        const std::uint16_t t = x.mem.u16(song.seg, static_cast<std::uint16_t>(song.off + 5));
        sw(0x058A, t);
        return t != 0;
    }

    // MUS 0838: all set shadow registers to the port, periodic call on again if playing.
    void flush()
    {
        for (unsigned reg = 0; reg < 0x100; ++reg)
            if (shadow(reg) != 0xFF)
                put(reg);
        if (w(0x026A) != 0)
            x.tdrv_set_periodic_stack({0x0A71, c}, w(0x0270));
    }

    // MUS 0E8E: recompute all frequencies after a pitch factor change.
    void repitch()
    {
        for (auto k = static_cast<std::int16_t>(w(0x0582)); k >= 0; --k) {
            const auto bx = static_cast<std::uint16_t>(2 * k);
            if (w(static_cast<std::uint16_t>(kTrack + bx)) == 0)
                continue;
            std::uint16_t ax = w(static_cast<std::uint16_t>(0x05B2 + bx));
            const unsigned reg = 0xA0 + static_cast<unsigned>(k);
            const auto cl = static_cast<std::uint8_t>((ax >> 8) & 0x1C);
            const auto ch = static_cast<std::uint8_t>(shadow(reg + 0x10) & 0x20);
            if (w(0x0268) == 0x100)
                ax = static_cast<std::uint16_t>((ax & 0x03FF) | (cl | ch) << 8);
            else
                ax = scale(ax, cl, ch);
            wr_if_diff(reg, static_cast<std::uint8_t>(ax));
            wr_if_diff(reg + 0x10, static_cast<std::uint8_t>(ax >> 8));
        }
    }

    // MUS 0A71: timer routine (one call per tick of CS:0270 PIT ticks).
    void tick()
    {
        if (w(0x026A) == 0)
            return;
        const auto old = static_cast<std::int8_t>(b(0x05B1));
        sb(0x05B1, static_cast<std::uint8_t>(old - 1));
        if (old <= 0) { // jl after dec: one row per CS:05B0 calls
            sb(0x05B1, static_cast<std::uint8_t>(b(0x05B1) + b(0x05B0)));
            if (!rows())
                return;
        } else {
            if (old == 1)
                count_down();
            if (w(0x0272) == 0)
                return;
        }
        fade();
    }

    // MUS 0A8B / 0B4B: row countdown CS:0278 for the callback (function 4).
    void count_down()
    {
        const auto n = static_cast<std::uint16_t>(w(0x0278) - 1);
        sw(0x0278, n);
        if (n == 0)
            sw(0x0278, call_back(4, seek_flag_ax()));
    }

    // MUS 0AB7…0B74: process rows; false when the song ended for good (no fade step).
    bool rows()
    {
        for (;;) {
            std::uint16_t cx = 0;
            bool ended = false;
            std::uint16_t ax = w(0x026E);
            for (auto bx = static_cast<std::int16_t>(2 * w(0x0582)); bx >= 0; bx = static_cast<std::int16_t>(bx - 2)) {
                const auto ubx = static_cast<std::uint16_t>(bx);
                std::uint16_t si = w(static_cast<std::uint16_t>(kTrack + ubx));
                if (si == 0)
                    continue;
                ++cx;
                if (ax < w(static_cast<std::uint16_t>(kNext + ubx)))
                    continue;
                const std::uint8_t al = lodsb(si);
                bool stop_track = al == 0;
                if (!stop_track && al != 0x80)
                    stop_track = event(al, si, ubx);
                if (stop_track) {
                    if (end_track(ubx)) { // carry left over: song end
                        ended = true;
                        break;
                    }
                    ax = w(0x026E);
                    continue;
                }
                const std::uint8_t wait = lodsb(si);
                sw(static_cast<std::uint16_t>(kNext + ubx), static_cast<std::uint16_t>(w(static_cast<std::uint16_t>(kNext + ubx)) + wait));
                sw(static_cast<std::uint16_t>(kTrack + ubx), si);
                ax = w(0x026E);
            }
            if (!ended) {
                if (cx != 0) {
                    const auto row = static_cast<std::uint16_t>(w(0x026E) + 1);
                    sw(0x026E, row);
                    if (row != 0)
                        return true;
                }
            }
            // MUS 0B26: song end – repeat or finish
            std::uint16_t n = w(0x026A);
            const std::uint16_t reps = w(0x026C);
            if (n > reps) {
                R r;
                r.ax = n;
                r.cx = reps;
                r.bx = 0;
                callback(r);
                sw(0x026A, 0);
                return false;
            }
            ++n;
            if (n != 0)
                sw(0x026A, n);
            sb(0x05B1, 0);
            start(w(0x0274));
            count_down();
        }
    }

    // MUS 0B77…0CB3: fade step and carrier levels.
    void fade()
    {
        const std::uint16_t step = w(0x0272);
        if (step == 0) {
            if (w(0x0280) != 0)
                levels();
            return;
        }
        // cwd; mov dl, ah: DX = step >> 8 (arithmetic); add/adc into CS:0280:027F (8.8)
        std::uint16_t dx = static_cast<std::uint16_t>((step & 0x8000 ? 0xFF00 : 0) | (step >> 8));
        const unsigned lo = static_cast<unsigned>(step & 0xFF) + b(0x027F);
        sb(0x027F, static_cast<std::uint8_t>(lo));
        dx = static_cast<std::uint16_t>(dx + w(0x0280) + (lo >> 8));
        if (dx >= 0x100) {
            const bool neg = (static_cast<std::uint16_t>(dx - 0x100) & 0x8000) != 0;
            dx = 0;
            sw(0x0272, 0);
            if (!neg) {
                sw(0x0280, 0x100);
                call_back(6, 0xFFFF, 0x100);
                levels();
                return;
            }
        }
        sw(0x0280, dx);
        if (dx == 0) {
            for (auto k = static_cast<std::int16_t>(w(0x0582)); k >= 0; --k)
                wr_if_diff(0x40u + b(static_cast<std::uint16_t>(kCarOp + k)), 0xFF);
            call_back(6, 0xFFFF, 0);
            return;
        }
        for (auto k = static_cast<std::int16_t>(w(0x0582)); k >= 0; --k) {
            const auto bx = static_cast<std::uint16_t>(2 * k);
            if (w(static_cast<std::uint16_t>(kTrack + bx)) == 0)
                continue;
            const auto lvl = static_cast<std::uint8_t>((static_cast<std::uint32_t>(w(static_cast<std::uint16_t>(0x058C + bx))) * dx) >> 8);
            const std::uint16_t nl = w(static_cast<std::uint16_t>(0x059E + bx));
            const auto t = static_cast<std::uint16_t>(lvl * static_cast<std::uint8_t>(nl));
            const auto al = static_cast<std::uint8_t>(((nl >> 8) | (t >> 8)) ^ 0x3F);
            wr_if_diff(0x40u + b(static_cast<std::uint16_t>(kCarOp + k)), al);
        }
        call_back(6, 0xFFFF, dx);
    }

    // MUS 0C5E: carrier levels from channel level and note level (no fade).
    void levels()
    {
        for (auto k = static_cast<std::int16_t>(w(0x0582)); k >= 0; --k) {
            const auto bx = static_cast<std::uint16_t>(2 * k);
            if (w(static_cast<std::uint16_t>(kTrack + bx)) == 0)
                continue;
            const std::uint16_t cl = w(static_cast<std::uint16_t>(0x058C + bx));
            std::uint16_t ax = w(static_cast<std::uint16_t>(0x059E + bx));
            if ((cl >> 8) == 0) {
                const auto t = static_cast<std::uint16_t>(static_cast<std::uint8_t>(cl) * static_cast<std::uint8_t>(ax));
                ax = static_cast<std::uint16_t>((t >> 8) | (ax & 0xFF00));
            }
            const auto al = static_cast<std::uint8_t>((static_cast<std::uint8_t>(ax) ^ 0x3F) | (ax >> 8));
            wr_if_diff(0x40u + b(static_cast<std::uint16_t>(kCarOp + k)), al);
        }
    }

    // MUS 034A / 03E2: fade step for `t` (in timer units 0x4A9 = 1 ms).
    std::uint16_t fade_step(std::uint16_t t, bool& instant) const
    {
        instant = false;
        const std::uint32_t p = 0x4A9u * t;
        const std::uint16_t cx = w(0x0270);
        if ((p >> 16) >= cx)
            return 0; // "too slow": caller uses 1 / FFFFh
        const auto q = static_cast<std::uint16_t>(p / cx);
        if (q > 0x8000)
            return 0;
        if (q <= 2) {
            instant = true;
            return 0;
        }
        return static_cast<std::uint16_t>(0x10000u / q);
    }
};

} // namespace

std::uint32_t Program::mus_entry(std::uint16_t c, std::uint16_t off, const std::vector<std::uint16_t>& a)
{
    Mus m{*this, c};
    auto arg = [&a](std::size_t i) -> std::uint16_t { return i < a.size() ? a[i] : 0; };
    switch (off) {
    case 0x0F9E: { // orig: MUS 0F9E mus_init(module, port) – entry 0
        if (timer_is_installed() == 0)
            return 0;
        m.sw(0x027A, 0x057E);
        m.sw(0x027C, c);
        timer_watchdog();
        const std::uint16_t port = arg(2);
        DrvRegs r;
        r.ax = port;
        r.bx = 0x102;
        psm_service(r);
        bool answered = false;
        if (r.bx != 0x102) { // a loaded MUS answered
            if (port == 0 || r.ax == port) {
                m.sw(0x0580, r.ax);
                m.sw(0x0264, r.cx);
                m.sw(0x0586, static_cast<std::uint8_t>(r.dx));
                m.sw(0x0588, static_cast<std::uint8_t>(r.dx >> 8));
                answered = true;
            } else {
                r.ax = port; // xchg bx, ax (BX = port argument)
            }
        }
        if (!answered) {
            if (static_cast<std::int16_t>(r.ax) >= 0x200)
                m.sw(0x0580, r.ax);
            const std::uint16_t cal = timer_calibrate();
            if (cal >= 0x100)
                return 0;
            m.sw(0x0264, cal);
            // PIT channel 2 runs while the OPL status port is read 100h times: t PIT ticks.
            // Port: t from the DOSBox-X measurement (0586 = 3, 0588 = 15), see sound.md.
            constexpr std::uint16_t t = 456;
            m.sw(0x0586, static_cast<std::uint16_t>(0x03F6 / t + 1));
            m.sw(0x0588, static_cast<std::uint16_t>(0x1B9A / t));
            for (unsigned reg = 0; reg < 0x100; ++reg)
                if (m.shadow(reg) != 0xFF)
                    m.put(reg);
        }
        r = {};
        r.es = c;
        r.di = 0x12;
        r.bx = 0;
        r.dx = 0x0F21;
        psm_service(r);
        r.bx = 0x8006;
        r.cx = 0;
        psm_service(r);
        if (r.cx != 0) {
            m.sw(0x027A, r.di);
            m.sw(0x027C, r.es);
        }
        tdrv_set_stack({0x0262, c});
        return 0xFFFF;
    }
    case 0x10BD: { // orig: MUS 10BD mus_shutdown – entry 1
        timer_watchdog();
        const std::uint16_t cx = m.w(0x0264);
        m.sw(0x0264, 0);
        if (cx == 0)
            return 0;
        m.stop();
        DrvRegs r;
        r.es = c;
        r.di = 0x12;
        r.bx = 1;
        psm_service(r);
        tdrv_set_periodic_stack({0, 0}, 0);
        tdrv_set_stack({0, 0});
        return 0;
    }
    case 0x10FC: { // orig: MUS 10FC mus_channel_level(k, v) – entry 2
        timer_watchdog();
        std::uint16_t ax = arg(1);
        const auto k = static_cast<std::int16_t>(arg(0));
        if (k < 0) {
            DrvRegs r;
            r.ax = static_cast<std::uint16_t>(~k);
            r.cx = ax;
            r.bx = 6;
            m.callback(r);
            return r.ax;
        }
        if (k == 0) {
            if (ax > 0x100)
                return m.w(0x058C);
            for (std::uint16_t i = 0; i <= 0x10; i += 2)
                m.sw(static_cast<std::uint16_t>(0x058C + i), ax);
            return m.call_back(6, 0xFFFF, ax);
        }
        if (k - 1 > 8)
            return 0;
        if (ax > 0x100) // index not doubled here (original): unaligned word
            return m.w(static_cast<std::uint16_t>(0x058C + (k - 1)));
        const auto o = static_cast<std::uint16_t>(0x058C + 2 * (k - 1));
        const std::uint16_t old = m.w(o);
        m.sw(o, ax);
        return old;
    }
    case 0x0282: { // orig: MUS 0282 mus_tempo(f) – entry 3
        timer_watchdog();
        const std::uint16_t old = m.w(0x0266), f = arg(0);
        if (f >= 0x10 && f <= 0x1000) {
            m.sw(0x0266, f);
            if (m.w(0x026A) != 0)
                m.set_rate(f);
        }
        timer_watchdog();
        return old;
    }
    case 0x02BA: { // orig: MUS 02BA mus_pitch(f) – entry 4
        timer_watchdog();
        const std::uint16_t old = m.w(0x0268), f = arg(0);
        if (f >= 0x10 && f <= 0x1000 && old != f) {
            m.sw(0x0268, f);
            if (m.w(0x026A) != 0)
                m.repitch();
        }
        timer_watchdog();
        return old;
    }
    case 0x02F9: { // orig: MUS 02F9 mus_select(song) – entry 5
        timer_watchdog();
        m.sw(0x0278, 0);
        if (m.w(0x0264) == 0)
            return 0;
        if (m.w(0x026A) != 0)
            m.stop();
        const FarPtr song{arg(0), arg(1)};
        if (song.off | song.seg) {
            if (!m.check(song))
                return 0;
        }
        m.sw(0x0276, song.seg);
        m.sw(0x0274, song.off);
        return (song.off | song.seg) ? m.w(0x058A) : 0;
    }
    case 0x033D: // orig: MUS 033D mus_song – entry 6
        timer_watchdog();
        return m.w(0x0274) | static_cast<std::uint32_t>(m.w(0x0276)) << 16;
    case 0x034A: { // orig: MUS 034A mus_fade_in(t, reps) – entry 7
        timer_watchdog();
        if (m.w(0x0264) == 0)
            return 0;
        if (m.w(0x026A) == 0) {
            if ((m.w(0x0274) | m.w(0x0276)) == 0)
                return 0;
            m.sw(0x026C, arg(1));
            m.sw(0x0280, 0);
            m.start(m.w(0x0274));
            m.sw(0x026A, static_cast<std::uint16_t>(m.w(0x026A) + 1));
            m.sb(0x027F, 0);
        }
        if (m.w(0x0280) == 0x100)
            return 0;
        bool instant = false;
        std::uint16_t s = 0;
        if (arg(0) == 0) {
            instant = true;
        } else {
            s = m.fade_step(arg(0), instant);
            if (!instant && s == 0)
                s = 1;
        }
        if (instant) {
            m.sw(0x0272, 0);
            m.sb(0x027F, 0);
            m.sw(0x0280, 0x100);
            return 0x100;
        }
        m.sw(0x0272, s);
        return s;
    }
    case 0x03E2: { // orig: MUS 03E2 mus_fade_out(t) – entry 8
        timer_watchdog();
        if (m.w(0x0264) == 0 || m.w(0x026A) == 0 || m.w(0x0280) == 0)
            return 0;
        m.sb(0x027F, 0);
        if (m.w(0x0280) >= 0x100)
            m.sw(0x0280, 0x100);
        bool instant = false;
        std::uint16_t s = 0;
        if (arg(0) == 0) {
            instant = true;
        } else {
            s = m.fade_step(arg(0), instant);
            if (!instant)
                s = s == 0 ? 0xFFFF : static_cast<std::uint16_t>(-s);
        }
        if (instant) {
            m.sw(0x0272, 0x8000);
            m.sw(0x0280, 0);
            m.sb(0x027F, 0);
            return 0x100;
        }
        m.sw(0x0272, s);
        return s;
    }
    case 0x0466: // orig: MUS 0466 mus_fade_level – entry 9
        timer_watchdog();
        return m.w(0x0280);
    case 0x0470: { // orig: MUS 0470 mus_play(reps) – entry 10
        timer_watchdog();
        m.sw(0x0278, 0);
        if (m.w(0x0264) == 0)
            return 0;
        if (m.w(0x026A) != 0)
            m.stop();
        if ((m.w(0x0274) | m.w(0x0276)) == 0)
            return 0;
        m.sw(0x026C, arg(0));
        m.sw(0x0280, 0x100);
        m.start(m.w(0x0274));
        m.sw(0x026A, static_cast<std::uint16_t>(m.w(0x026A) + 1));
        m.sb(0x027F, 0);
        m.sw(0x0272, 0);
        return 0;
    }
    case 0x04C9: // orig: MUS 04C9 mus_stop – entry 11
        timer_watchdog();
        m.sw(0x0278, 0);
        if (m.w(0x0264) != 0 && m.w(0x026A) != 0)
            m.stop();
        return 0;
    case 0x04EE: // orig: MUS 04EE mus_row – entry 12
        timer_watchdog();
        return m.w(0x026E);
    case 0x04F8: // orig: MUS 04F8 mus_state – entry 13
        timer_watchdog();
        return m.w(0x026A);
    case 0x0502: { // orig: MUS 0502 mus_seek(n) – entry 14 (no watchdog)
        m.sb(0x027E, 1);
        m.sw(0x0278, 0);
        m.sw(0x026C, 0);
        if (m.w(0x0264) == 0) // CS:027E stays 1 (original)
            return 0;
        if (m.w(0x026A) != 0)
            m.stop();
        if ((m.w(0x0274) | m.w(0x0276)) == 0)
            return 0;
        m.start(m.w(0x0274));
        m.sw(0x026A, static_cast<std::uint16_t>(m.w(0x026A) + 1));
        m.sw(0x0280, 0x100);
        m.sb(0x027F, 0);
        m.sw(0x0272, 0);
        const auto n = static_cast<std::uint16_t>(arg(0) - 1);
        do
            m.tick();
        while (m.w(0x026E) <= n && m.w(0x026A) != 0);
        m.sb(0x027E, 0);
        m.flush();
        return m.w(0x026E);
    }
    default: {
        char buf[48];
        std::snprintf(buf, sizeof buf, "MUS entry %04X unknown", off);
        throw std::logic_error(buf);
    }
    }
}

void Program::mus_timer(std::uint16_t c)
{
    Mus m{*this, c};
    m.tick();
}

// orig: MUS 0F21 mus_service – BX = 0100h…0102h: answer with port/calibration/waits; 0103h
// (AL ≠ 0, DX = own port, 9 channels): give up channel 8; 8009h: callback = ES:DI; 800Ah:
// default callback; everything (also 0103h/8009h/800Ah) is passed on to the next handler.
void Program::mus_service(std::uint16_t c, DrvRegs& r)
{
    Mus m{*this, c};
    const auto bh = static_cast<std::uint8_t>(r.bx >> 8), bl = static_cast<std::uint8_t>(r.bx);
    if (bh == 0x80) {
        if (bl == 9) {
            m.sw(0x027A, r.di);
            m.sw(0x027C, r.es);
        } else if (bl == 0x0A) {
            m.sw(0x027A, 0x057E);
            m.sw(0x027C, c);
        }
    } else if (bl < 3) {
        if (bh == 1) {
            r.cx = m.w(0x0264);
            r.ax = m.w(0x0580);
            r.dx = static_cast<std::uint16_t>(m.b(0x0586) | m.b(0x0588) << 8);
            r.bx = 0;
            return;
        }
    } else if (bl == 3 && bh == 1 && r.dx == m.w(0x0580) && static_cast<std::uint8_t>(r.ax) != 0 &&
               m.w(0x0582) == 8) {
        m.sw(0x0582, 7);
        m.sw(0x07A6, 0);
    }
    drv_far_call(m.x.mem.ptr(c, 0x0014), r);
}

} // namespace bifi::engine
