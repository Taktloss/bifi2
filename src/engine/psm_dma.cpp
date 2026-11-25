// Bi-Fi 2 source port – PSMDRV.DAT module 3 "DMA 1.02" (PSM 2.00, N. Schmidt & J. Heß): digital
// output for the Sound Blaster 16 (stereo). Ported 1:1 on the module's memory; the hardware is
// the emulated one of core/pchw.h. Doc: docs/modules/dma.md, docs/modules/pchw.md.
// Addresses: "DMA3 XXXX" = offset in the unpacked module (its own segment after linking).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <array>
#include <cstdio>
#include <stdexcept>

namespace bifi::engine {

namespace {

const std::uint16_t kSeg2975 = core::ghidra_seg(0x2975);
constexpr std::uint16_t kDmaStubs = 0x03D2; // stub header DMA 1.02 (stubs from 03DC)

struct Dma {
    Xp01& x;
    std::uint16_t c;
    using R = Xp01::DrvRegs;

    std::uint8_t b(std::uint16_t o) const { return x.mem.u8(c, o); }
    std::uint16_t w(std::uint16_t o) const { return x.mem.u16(c, o); }
    void sb(std::uint16_t o, std::uint8_t v) { x.mem.set8(c, o, v); }
    void sw(std::uint16_t o, std::uint16_t v) { x.mem.set16(c, o, v); }
    std::uint8_t in(std::uint16_t p) { return x.io_in(p); }
    void out(std::uint16_t p, std::uint8_t v) { x.io_out(p, v); }
    void cli() { x.io_if(false); }
    void sti() { x.io_if(true); }
    static std::uint16_t lo_sub(std::uint16_t dx, std::uint8_t n) // "sub dl, n" (DH unchanged)
    {
        return static_cast<std::uint16_t>((dx & 0xFF00) | static_cast<std::uint8_t>(dx - n));
    }
    // INT 21h/25h, 35h: interrupt vector table at 0000:0000
    FarPtr get_vec(std::uint8_t v) const { return x.mem.ptr(0, static_cast<std::uint16_t>(v * 4)); }
    void set_vec(std::uint8_t v, FarPtr p) { x.mem.set_ptr(0, static_cast<std::uint16_t>(v * 4), p); }
    static std::uint8_t irq_vector(std::uint16_t irq) // "cmp al, 8; jb; add al, 60h" + 08h
    {
        auto al = static_cast<std::uint8_t>(irq);
        if (al >= 8)
            al = static_cast<std::uint8_t>(al + 0x60);
        return static_cast<std::uint8_t>(al + 8);
    }

    // DMA3 0A2F
    void stop_flags()
    {
        if (b(0x26C0) != 0)
            return;
        sb(0x1A36, 0);
        sw(0x1A30, 0);
        sb(0x0282, b(0x1A32));
    }

    // DMA3 0D73: find the card's IRQ – vectors of IRQ 2, 3, 5, 7, 9–12, 15 on 0D14…0D4F,
    // DSP F2h, wait for a hit (CS:0D12) over BIOS ticks; CS:027E = mask, CS:027C = IRQ.
    void irq_search()
    {
        sw(0x027C, 0);
        sw(0x027E, 0);
        sw(0x0D12, 0);
        static constexpr std::array<std::pair<std::uint8_t, std::uint16_t>, 9> kVec{{
            {0x77, 0x0D4F}, {0x74, 0x0D4A}, {0x73, 0x0D45}, {0x72, 0x0D40}, {0x71, 0x0D3B},
            {0x0F, 0x0D23}, {0x0D, 0x0D1E}, {0x0B, 0x0D19}, {0x0A, 0x0D14}}};
        std::array<FarPtr, 9> saved{};
        for (std::size_t i = 0; i < kVec.size(); ++i) {
            saved[i] = get_vec(kVec[i].first);
            set_vec(kVec[i].first, {kVec[i].second, c});
        }
        cli();
        std::uint16_t masks = in(0xA1);
        masks = static_cast<std::uint16_t>(masks << 8 | in(0x21));
        const std::uint16_t ax = masks & 0x6153;
        out(0x21, static_cast<std::uint8_t>(ax));
        out(0xA1, static_cast<std::uint8_t>(ax >> 8));
        sti();
        std::uint8_t ah = 5;
        std::uint16_t cx = 0, dx = 0, bx = 0;
        for (;;) { // 0E40
            in(static_cast<std::uint16_t>(w(0x0260) + 2));
            dx = w(0x0260);
            cx = 0;
            std::uint8_t al;
            do
                al = in(dx) & 0x80;
            while (--cx != 0 && al != 0);
            if (al & 0x80)
                break;
            out(dx, 0xF2);
            bx = x.bios_tick_read();
            cx = static_cast<std::uint16_t>((cx & 0xFF00) | 5); // mov cl, 5 (CH from the busy loop)
            bool hit = false;
            for (;;) { // 0E65
                dx = w(0x0D12);
                if (dx != 0) {
                    hit = true;
                    break;
                }
                if (bx == x.bios_tick_read())
                    continue;
                bx = x.bios_tick_read();
                if (--cx == 0)
                    break;
            }
            if (!hit) {
                if (--ah != 0)
                    continue;
                break;
            }
            // 0E8F: the hit must stay for 2 ticks and be a single bit
            cx = 2;
            bool stable = true;
            for (;;) {
                if (dx != w(0x0D12)) {
                    stable = false;
                    break;
                }
                if (bx == x.bios_tick_read())
                    continue;
                bx = x.bios_tick_read();
                if (--cx == 0)
                    break;
            }
            if (stable) {
                bx = static_cast<std::uint16_t>(-dx & dx);
                if (dx == bx) {
                    sw(0x027E, dx);
                    cx = 0x10;
                    do
                        dx = static_cast<std::uint16_t>(dx << 1);
                    while (--cx != 0 && dx != 0);
                    sw(0x027C, cx);
                    sb(0x027E, static_cast<std::uint8_t>(b(0x027E) | ((cx & 8) >> 1)));
                    break;
                }
            }
            --ah; // 0E82
            sw(0x0D12, 0);
            if (ah == 0)
                break;
        }
        cli(); // 0ECC
        out(0x21, static_cast<std::uint8_t>(in(0x21) | static_cast<std::uint8_t>(masks)));
        out(0xA1, static_cast<std::uint8_t>(in(0xA1) | static_cast<std::uint8_t>(masks >> 8)));
        sti();
        for (std::size_t i = kVec.size(); i-- > 0;)
            set_vec(kVec[i].first, saved[i]);
    }

    // DMA3 0F29: hook the card's IRQ (handler 0A49), unmask it; leaves IF clear.
    void hook_irq()
    {
        const std::uint8_t v = irq_vector(w(0x027C));
        const FarPtr old = get_vec(v);
        sw(0x0276, old.off);
        sw(0x0278, old.seg);
        set_vec(v, {0x0A49, c});
        cli();
        std::uint16_t ax = in(0xA1);
        ax = static_cast<std::uint16_t>(ax << 8 | in(0x21));
        sw(0x0280, ax);
        ax = static_cast<std::uint16_t>(ax & ~w(0x027E));
        out(0x21, static_cast<std::uint8_t>(ax));
        out(0xA1, static_cast<std::uint8_t>(ax >> 8));
    }

    // DMA3 0F73: old vector and PIC masks back.
    void unhook_irq()
    {
        const FarPtr old = x.mem.ptr(c, 0x0276);
        if (old.seg != 0 || old.off != 0) {
            const std::uint16_t ax = w(0x0280);
            out(0x21, static_cast<std::uint8_t>(ax));
            out(0xA1, static_cast<std::uint8_t>(ax >> 8));
            set_vec(irq_vector(w(0x027C)), old);
        }
        sw(0x0276, 0);
        sw(0x0278, 0);
    }

    void callback() // lcall cs:[1A3C]
    {
        R r;
        x.drv_far_call(x.mem.ptr(c, 0x1A3C), r);
    }

    // DMA3 0BD3: state of the output while stopping (0 = stopped). AX as in the original.
    std::uint16_t stop_poll()
    {
        std::uint16_t ax = 0;
        if (b(0x1A32) == 0) {
            sb(0x0BE5, 0);
            sw(0x0BE8, ax);
            return ax;
        }
        sb(0x0BE5, static_cast<std::uint8_t>(b(0x0BE5) - 1));
        const bool if_saved = x.io_if_state();
        if (b(0x0BE5) != 0) {
            if (b(0x1A32) == 0) {
                sw(0x0BE8, ax);
                return ax;
            }
            if (!(b(0x1A32) & 0x80))
                return 0xFFFE;
            return count_voices(if_saved);
        }
        // 0C4F: DMA count of the channel – unchanged 10 times: the output has stopped
        cli();
        out(0x0C, static_cast<std::uint8_t>(ax));
        const auto cnt_port = static_cast<std::uint16_t>((w(0x06A3) << 1) + 1);
        std::uint8_t lo = in(cnt_port);
        const std::uint8_t hi = in(cnt_port);
        ax = static_cast<std::uint16_t>((hi << 8 | lo) + 1);
        if (ax != 0 && ax != w(0x0BE8)) {
            sw(0x0BE8, ax); // 0C39
            sb(0x0BE6, 0x0A);
        } else {
            sb(0x0BE6, static_cast<std::uint8_t>(b(0x0BE6) - 1)); // 0C71
            if (b(0x0BE6) & 0x80) {
                in(static_cast<std::uint16_t>(w(0x0260) + 2));
                sb(0x1A32, 0);
                sb(0x1A36, 0);
                callback();
                x.io_if(if_saved);
                return 0;
            }
        }
        if (b(0x1A32) & 0x80) // 0C43
            return count_voices(if_saved);
        x.io_if(if_saved);
        return 0xFFFF;
    }

    // DMA3 0BFF…0C37 (entered with AX = 0): counts voices; the test reads the handler of voice 0
    // (CS:1B26) for every voice – original behaviour.
    std::uint16_t count_voices(bool if_saved)
    {
        cli();
        std::uint16_t ax = 0;
        auto bx = static_cast<std::uint16_t>(w(0x1A62) << 1);
        const auto cx = static_cast<std::uint16_t>(w(0x1A64) << 1);
        for (;;) {
            bx = static_cast<std::uint16_t>(bx - 2);
            if (bx & 0x8000)
                break;
            if (w(0x1B26) == 0x1E0B)
                continue;
            ++ax;
            if (bx >= cx)
                ax = static_cast<std::uint16_t>(ax + 0x100);
        }
        if (ax == 0 && b(0x26C0) == 0)
            ax = b(0x1A32);
        x.io_if(if_saved);
        return ax;
    }

    // DMA3 0C99: stop the output via the DSP.
    void stop_dsp()
    {
        const bool if_saved = x.io_if_state();
        std::uint16_t cx = 0;
        auto dx = static_cast<std::uint16_t>(w(0x0260) + 2);
        in(dx);
        dx = static_cast<std::uint16_t>(dx - 2);
        bool busy_seen = false;
        for (;;) { // 0CA7
            sti();
            if (b(0x1A32) == 0)
                break;
            cli();
            const bool busy = (in(dx) & 0x80) != 0;
            --cx;
            if (busy) {
                busy_seen = true;
                break;
            }
            if (cx == 0) {
                out(0x0A, static_cast<std::uint8_t>(4 | b(0x06A3)));
                sb(0x1A32, 0);
                break;
            }
        }
        if (busy_seen) { // 0CE9
            while (in(dx) & 0x80) {
            }
            out(dx, 0xD0);
            in(dx);
            in(0x08);
            in(static_cast<std::uint16_t>(dx + 2));
            out(0x0A, static_cast<std::uint8_t>(4 | b(0x06A3)));
            sb(0x1A32, 0);
            callback();
            x.io_if(if_saved);
            return;
        }
        // 0CC7: direct DAC output of the silence value
        cx = 0;
        std::uint8_t al;
        do
            al = in(dx) & 0x80;
        while (--cx != 0 && al != 0);
        if (!(al & 0x80)) {
            out(dx, 0x10);
            cx = 0x1000;
            do
                al = in(dx) & 0x80;
            while (--cx != 0 && al != 0);
            if (!(al & 0x80))
                out(dx, 0x80);
        }
        callback();
        x.io_if(if_saved);
    }

    // DMA3 1240 (entry 2): end of the output, hardware back to its old state.
    void shutdown()
    {
        x.timer_watchdog();
        cli();
        const std::uint16_t old = w(0x027A);
        sw(0x027A, 0);
        if (old == 0) {
            sti();
            return;
        }
        sb(0x26C0, 0);
        stop_flags();
        std::uint16_t cx = 0, ax = 0;
        do
            ax = stop_poll();
        while (--cx != 0 && ax != 0);
        if (ax != 0)
            stop_dsp();
        const std::uint16_t ch = w(0x06A3);
        out(0x0A, static_cast<std::uint8_t>(ch | 4));
        out(0x0B, static_cast<std::uint8_t>(0x48 | ch));
        std::uint16_t dx = lo_sub(w(0x0260), 8);
        for (std::uint16_t k = 0; k < 8; ++k) {
            out(dx, b(static_cast<std::uint16_t>(0x06A9 + k)));
            out(static_cast<std::uint16_t>(dx + 1), b(static_cast<std::uint16_t>(0x06B3 + k)));
        }
        unhook_irq();
        R r;
        r.ax = 0;
        r.cx = 0;
        r.dx = dx;
        r.si = 0x06B1;
        r.bx = 0x020A;
        x.psm_service(r);
        r.bx = 0x800A;
        x.psm_service(r);
        r.es = c;
        r.di = 0x0012;
        r.bx = 1;
        x.psm_service(r);
        sti();
    }

    // DMA3 0FBE (entry 0): initialisation. Arguments after the module pointer: port, (unused),
    // DMA channel, voices. Returns AH = 1, AL = IRQ (or 0) – 0 on failure.
    std::uint16_t init(std::uint16_t port_arg, std::uint16_t dmach, std::uint16_t voices)
    {
        if (x.timer_is_installed() == 0) {
            sti();
            return 0;
        }
        while (w(0x027A) != 0)
            shutdown();
        if (dmach > 3) {
            sti();
            return 0;
        }
        sw(0x06A3, dmach);
        sb(0x06C8, static_cast<std::uint8_t>(1u << dmach));
        sb(0x06A2, b(static_cast<std::uint16_t>(0x06A5 + dmach)));
        x.timer_watchdog();
        R r;
        r.ax = port_arg;
        r.bx = 0x0202;
        x.psm_service(r);
        std::uint16_t ax = r.ax;
        bool taken = false;
        if (r.bx != 0x0202) { // another DMA module answered: its port and calibration
            if (port_arg == 0 || ax == port_arg) {
                sw(0x0260, static_cast<std::uint16_t>(ax | 0x0C));
                sw(0x027A, r.cx);
                taken = true;
            } else {
                ax = port_arg; // 1036: xchg bx, ax
            }
        }
        if (!taken) {
            if (static_cast<std::int16_t>(ax) >= 0x200 && !(ax & 0x0F))
                sw(0x0260, static_cast<std::uint16_t>(ax | 0x0C));
            ax = x.timer_calibrate();
            if (ax >= 0x80) {
                sti();
                return 0;
            }
            sw(0x027A, ax);
            if (!dsp_reset()) {
                sti();
                return 0;
            }
        }
        if (x.mem.ptr(c, 0x0276).seg == 0 && x.mem.ptr(c, 0x0276).off == 0) { // 10EE
            irq_search();
            if (w(0x027E) == 0) {
                sti();
                return 0;
            }
            hook_irq();
            sb(0x26C0, 0);
            stop_flags();
        }
        R n; // 1110: own node in the service chain
        n.es = c;
        n.di = 0x0012;
        n.bx = 0;
        n.dx = 0x1D2C;
        x.psm_service(n);
        sw(0x1A3E, c);
        sw(0x1A46, c);
        sw(0x26BA, c);
        auto bx = static_cast<std::int16_t>(voices);
        if (bx < 1)
            bx = 1;
        if (bx > 8)
            bx = 8;
        sw(0x1A64, static_cast<std::uint16_t>(bx + 1));
        sw(0x1A62, static_cast<std::uint16_t>(bx + 1));
        auto ubx = static_cast<std::uint16_t>(bx << 1);
        sw(0x1622, ubx);
        const auto quot = static_cast<std::uint8_t>(0x1FE / (ubx & 0xFF));
        std::uint16_t prio = 0xFF02;
        do {
            sw(static_cast<std::uint16_t>(ubx + 0x1A66), prio);
            prio = static_cast<std::uint16_t>((prio & 0x00FF) | static_cast<std::uint8_t>((prio >> 8) - quot) << 8);
            ubx = static_cast<std::uint16_t>(ubx - 2);
        } while (ubx != 0);
        sb(0x1A67, 0xFF);
        sb(0x1A32, 0);
        for (std::uint16_t i = 0; i < 0x200; i += 2)
            sw(static_cast<std::uint16_t>(0x162E + i), 0);
        for (std::uint16_t i = 0; i < 0x200; i += 2)
            sw(static_cast<std::uint16_t>(0x028A + i), 0x8080);
        sw(0x068A, 0x068A);
        // DMA buffer: linear address of CS:028A; too close to a 64-KiB page end → CS:048A
        const auto rol = static_cast<std::uint16_t>(c << 4 | c >> 12);
        std::uint16_t dxl = rol & 0x000F;
        std::uint16_t lin = rol & 0xFFF0;
        std::uint16_t buf = 0x028A;
        const std::uint32_t sum = static_cast<std::uint32_t>(lin) + buf;
        lin = static_cast<std::uint16_t>(sum);
        dxl = static_cast<std::uint16_t>((dxl & 0xFF00) | static_cast<std::uint8_t>(dxl + (sum >> 16)));
        if (lin > 0xFE00) {
            sw(0x068A, 0x048A);
            lin = static_cast<std::uint16_t>(lin + 0x200);
            ++dxl;
            buf = static_cast<std::uint16_t>(buf + 0x200);
        }
        sw(0x068C, buf);
        sw(0x068E, buf);
        sw(0x0698, lin);
        sb(0x069A, static_cast<std::uint8_t>(dxl));
        sw(0x0690, static_cast<std::uint16_t>((buf + 0x100) ^ w(0x068C)));
        sb(0x1A34, 1);
        R m; // 11D3: announce to the other modules, music callback (MUS 8009h)
        m.bx = 0x0209;
        m.ax = w(0x0260);
        m.es = c;
        m.di = 0x27C8;
        m.dx = 0x20A6;
        x.psm_service(m);
        m.bx = 0x8009;
        m.es = c;
        m.di = 0x27C8;
        m.dx = 0x20A6;
        x.psm_service(m);
        // 11FB: SB16 mixer – old values to CS:06B3, new ones from CS:06BD
        std::uint16_t dx = lo_sub(w(0x0260), 8);
        for (std::uint16_t k = 0; k < 8; ++k) {
            out(dx, b(static_cast<std::uint16_t>(0x06A9 + k)));
            const std::uint8_t old = in(static_cast<std::uint16_t>(dx + 1));
            sb(static_cast<std::uint16_t>(0x06B3 + k), old);
            out(static_cast<std::uint16_t>(dx + 1), b(static_cast<std::uint16_t>(0x06BD + k)));
        }
        sw(0x1D28, 0x0080);
        std::uint16_t res = 0;
        if (w(0x027E) != 0)
            res = b(0x027C);
        sti();
        return static_cast<std::uint16_t>(res + 0x100);
    }

    // DMA3 1058…10ED: DSP reset with PIT channel 2 as delay, speaker on. false = no DSP.
    bool dsp_reset()
    {
        out(0x61, static_cast<std::uint8_t>(in(0x61) & 0xFC));
        out(0x43, 0xB2);
        out(0x42, 4);
        out(0x42, 0);
        out(0x43, 0xA2);
        out(0x42, 4);
        std::uint16_t dx = lo_sub(w(0x0260), 6);
        out(dx, 1);
        out(0x61, static_cast<std::uint8_t>(in(0x61) | 1));
        std::uint16_t cx = 0x64;
        std::uint8_t al;
        do
            al = in(0x42);
        while (--cx != 0 && al != 0);
        out(dx, 0);
        out(0x61, static_cast<std::uint8_t>(in(0x61) & 0xFC));
        out(0x43, 0xA2);
        out(0x42, 0xC8);
        out(0x61, static_cast<std::uint8_t>(in(0x61) | 1));
        cx = 0x3E8;
        for (;;) { // 10C7
            dx = static_cast<std::uint16_t>(((dx & 0xFF00) | b(0x0260)) + 2); // mov dl, [260]; inc dx; inc dx
            if (in(dx) & 0x80) {
                dx = lo_sub(dx, 4);
                if (in(dx) == 0xAA)
                    break;
            }
            al = in(0x42); // 10BC
            if (--cx == 0 || al == 0)
                return false;
        }
        sti();
        dx = static_cast<std::uint16_t>((dx & 0xFF00) | b(0x0260));
        cx = 0x1000;
        do
            al = in(dx) & 0x80;
        while (--cx != 0 && al != 0);
        if (al & 0x80)
            return false;
        out(dx, 0xD1);
        return true;
    }
};

} // namespace

// ---------------------------------------------------------------- XP01 2975 side

// orig: XP01 2975:0469 psm_dma_init(module, port, a7, dma, voices) – shut down a linked DMA
// module, link the new one (stub header 2975:03D2, CS:03D0 = DS after linking), entry 0 with
// the 6 words; on failure unlink again. Returns entry 0's AX.
std::uint16_t Xp01::psm_dma_init(FarPtr module, std::uint16_t port, std::uint16_t a7, std::uint16_t dma,
                                 std::uint16_t voices)
{
    psm_dma_shutdown();
    std::uint16_t ds_after = 0;
    if (!psm_link_module(module, kDmaStubs, ds_after))
        return 0;
    mem.set16(kSeg2975, 0x03D0, ds_after);
    const auto ax = static_cast<std::uint16_t>(snd_stub(0x03DC, {module.off, module.seg, port, a7, dma, voices}));
    if (ax == 0) {
        psm_unlink_stubs(kDmaStubs);
        mem.set16(kSeg2975, 0x03D0, 0);
    }
    return ax;
}

// orig: XP01 2975:050B psm_dma_shutdown – entry 2 of a linked DMA module, then unlink.
void Xp01::psm_dma_shutdown()
{
    if (mem.u16(kSeg2975, 0x03D0) == 0)
        return;
    snd_stub(0x03E6, {});
    psm_unlink_stubs(kDmaStubs);
    mem.set16(kSeg2975, 0x03D0, 0);
}

std::uint32_t Xp01::dma_entry(std::uint16_t c, std::uint16_t off, const std::vector<std::uint16_t>& args)
{
    Dma d{*this, c};
    auto arg = [&](std::size_t i) -> std::uint16_t { return i < args.size() ? args[i] : 0; };
    switch (off) {
    case 0x0FBE: // orig: DMA3 0FBE init
        return d.init(arg(2), arg(4), arg(5));
    case 0x1240: // orig: DMA3 1240 shutdown
        d.shutdown();
        return 0;
    default: {
        char buf[64];
        std::snprintf(buf, sizeof buf, "DMA entry %04X not ported", off);
        throw std::logic_error(buf);
    }
    }
}

// orig: DMA3 1D2C – service chain handler: 8006h → MUS callback (ES:DI = 27C8, DX = 20A6,
// CX − 1); 02xxh with BH = CS:0262: 0202h → port/calibration (0F1B), 0206h with AX = port →
// callback, 0204h with AX = port and CX ≠ 0 → 0A2F, DX |= 1; everything else to the next.
void Xp01::dma_service(std::uint16_t c, DrvRegs& r)
{
    Dma d{*this, c};
    const auto bh = static_cast<std::uint8_t>(r.bx >> 8), bl = static_cast<std::uint8_t>(r.bx);
    auto answer_cb = [&] {
        --r.cx;
        r.es = c;
        r.di = 0x27C8;
        r.dx = 0x20A6;
    };
    if (bh == 0x80) {
        if (bl == 6) {
            answer_cb();
            return;
        }
    } else if (bh == d.b(0x0262)) {
        if (bl == 2) { // orig: DMA3 0F1B
            r.cx = d.w(0x027A);
            r.ax = d.w(0x0260) & 0xFFF0;
            r.bx = 0;
            return;
        }
        if (bl == 6) {
            if (r.ax == d.w(0x0260)) {
                answer_cb();
                return;
            }
        } else if (bl == 4 && r.ax == d.w(0x0260) && r.cx != 0) {
            d.stop_flags();
            r.dx |= 1;
        }
    }
    drv_far_call(mem.ptr(c, 0x0014), r);
}

// orig: DMA3 0D14…0D4F – IRQ handlers of the IRQ search: hit bit to CS:0D12 (master) or
// CS:0D13 (slave), acknowledge at the DSP, EOI.
void Xp01::dma_isr(std::uint16_t c, std::uint16_t off)
{
    Dma d{*this, c};
    std::uint16_t at = 0x0D12;
    std::uint8_t bit = 0;
    switch (off) {
    case 0x0D14: bit = 0x04; break;
    case 0x0D19: bit = 0x08; break;
    case 0x0D1E: bit = 0x20; break;
    case 0x0D23: bit = 0x80; break;
    case 0x0D3B: at = 0x0D13, bit = 0x02; break;
    case 0x0D40: at = 0x0D13, bit = 0x04; break;
    case 0x0D45: at = 0x0D13, bit = 0x08; break;
    case 0x0D4A: at = 0x0D13, bit = 0x10; break;
    default: at = 0x0D13, bit = 0x80; break; // 0D4F
    }
    d.sb(at, static_cast<std::uint8_t>(d.b(at) | bit));
    d.in(static_cast<std::uint16_t>(d.w(0x0260) + 2));
    if (at == 0x0D13)
        d.out(0xA0, 0x20);
    d.out(0x20, 0x20);
}

// ---------------------------------------------------------------- hardware glue (not original)

void Xp01::attach_pchw(core::PcHw* hw)
{
    pchw = hw;
    if (hw)
        hw->pic.on_irq = [this](std::uint8_t v) { irq_dispatch(v); };
}

std::uint8_t Xp01::io_in(std::uint16_t port)
{
    if (!pchw)
        throw std::logic_error("io_in without emulated hardware");
    if (pit)
        pchw->sb.set_now(pit->elapsed());
    const std::uint8_t v = pchw->in(port);
    if (hw_devlog)
        hw_devlog(5, port, v, 0);
    return v;
}

void Xp01::io_out(std::uint16_t port, std::uint8_t v)
{
    if (!pchw)
        throw std::logic_error("io_out without emulated hardware");
    if (pit)
        pchw->sb.set_now(pit->elapsed());
    if (hw_devlog)
        hw_devlog(4, port, v, 0);
    pchw->out(port, v);
}

void Xp01::io_if(bool on)
{
    if (pchw)
        pchw->pic.set_if(on);
}

bool Xp01::io_if_state() const { return pchw ? pchw->pic.if_flag() : true; }

// An interrupt from the emulated PIC: the handler in the vector table (only ported handlers).
void Xp01::irq_dispatch(std::uint8_t vector)
{
    if (hw_devlog)
        hw_devlog(6, vector, 0, 0);
    const FarPtr h = mem.ptr(0, static_cast<std::uint16_t>(vector * 4));
    DrvRegs r;
    drv_far_call(h, r);
}

std::uint16_t Xp01::bios_tick_read()
{
    if (test_stubs) { // the test bench rule (tests/re/xp01diff.py)
        if (++bios_tick_reads_ % 16 == 0)
            mem.set32(0, 0x046C, mem.u32(0, 0x046C) + 1);
        return mem.u16(0, 0x046C);
    }
    if (hw_spin)
        hw_spin();
    return pit ? static_cast<std::uint16_t>(pit->bios_ticks()) : mem.u16(0, 0x046C);
}

} // namespace bifi::engine
