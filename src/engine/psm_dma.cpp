// Bi-Fi 2 source port – PSMDRV.DAT module 3 "DMA 1.02" (PSM 2.00, N. Schmidt & J. Heß): digital
// output for the Sound Blaster 16 (stereo). Ported 1:1 on the module's memory; the hardware is
// the emulated one of core/pchw.h. Doc: docs/modules/dma.md, docs/modules/pchw.md.
// Addresses: "DMA3 XXXX" = offset in the unpacked module (its own segment after linking).
// Shared by XP00 and XP01 (engine::Program): both load the same PSMDRV.DAT.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace bifi::engine {

namespace {

constexpr std::uint16_t kDmaStubs = 0x03D2; // stub header DMA 1.02 (stubs from 03DC)

struct Dma {
    Program& x;
    std::uint16_t c;
    using R = Program::DrvRegs;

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

    // ------------------------------------------------------------ output (step 3)

    [[noreturn]] void unreachable(const char* what) const
    {
        throw std::logic_error(std::string("DMA3: ") + what);
    }
    std::int8_t sb8(std::uint16_t o) const { return static_cast<std::int8_t>(b(o)); }
    void inc8(std::uint16_t o) { sb(o, static_cast<std::uint8_t>(b(o) + 1)); }
    void dec8(std::uint16_t o) { sb(o, static_cast<std::uint8_t>(b(o) - 1)); }
    std::uint8_t xchg8(std::uint16_t o, std::uint8_t v)
    {
        const std::uint8_t old = b(o);
        sb(o, v);
        return old;
    }
    // "in al, dx; and al, 80h; loopne": true = the DSP is ready (bit 7 clear) within cx reads
    bool dsp_wait(std::uint16_t dx, std::uint16_t cx)
    {
        std::uint8_t al;
        do
            al = in(dx) & 0x80;
        while (--cx != 0 && al != 0);
        return al == 0;
    }
    // Busy wait of the original for an interrupt of the card (2590, 2A88): the port lets
    // virtual time pass. The test bench has no time source there (cpu_spin throws).
    void wait_irq()
    {
        sti();
        x.cpu_spin();
    }

    // DMA3 06CE: mixing buffer (16 bit + 80h, limited to 0…255) into the other half of the
    // DMA double buffer. After a restart (CS:1D2B) first back to the half the card plays next.
    void out_mix()
    {
        if (b(0x1D2B) != 0) {
            sb(0x1D2B, 0);
            sb(0x0697, 1);
            sw(0x068C, static_cast<std::uint16_t>(w(0x068E) ^ w(0x0690)));
        }
        auto di = static_cast<std::uint16_t>(w(0x068C) ^ w(0x0690));
        sw(0x068C, di);
        std::uint16_t si = 0x1420;
        for (unsigned k = 0; k < 0x100; ++k, si = static_cast<std::uint16_t>(si + 2)) {
            const auto ax = static_cast<std::uint16_t>(w(si) + 0x80);
            std::uint8_t al = static_cast<std::uint8_t>(ax);
            if (ax >> 8)
                al = (ax & 0x8000) ? 0x00 : 0xFF;
            sb(di++, al);
        }
    }

    // DMA3 071E: silence (80h) into the other half.
    void out_silence()
    {
        if (b(0x1D2B) != 0) {
            sb(0x1D2B, 0);
            sb(0x0697, 1);
            sw(0x068C, static_cast<std::uint16_t>(w(0x068E) ^ w(0x0690)));
        }
        auto di = static_cast<std::uint16_t>(w(0x068C) ^ w(0x0690));
        sw(0x068C, di);
        for (unsigned k = 0; k < 0x80; ++k, di = static_cast<std::uint16_t>(di + 2))
            sw(di, 0x8080);
    }

    // DMA3 076A…0789 / 13AB…13C4: output rate BX in Hz; CS:069E:069C = 1 192 800 / rate (16.16).
    void set_rate(std::uint16_t bx)
    {
        sw(0x06A0, bx);
        constexpr std::uint32_t kPit = 0x00123360;
        sw(0x069E, static_cast<std::uint16_t>(kPit / bx));
        sw(0x069C, static_cast<std::uint16_t>(((kPit % bx) << 16) / bx));
        sb(0x06C6, 1);
    }

    // DMA3 074E: overload – rate 1000 Hz lower (low byte cleared, at least 11025).
    // true (CF) = already at the minimum.
    bool rate_down()
    {
        std::uint16_t bx = w(0x06A0);
        if (bx <= 0x2B11)
            return true;
        bx = static_cast<std::uint16_t>((bx - 0x3E8) & 0xFF00);
        if (bx < 0x2B11)
            bx = 0x2B11;
        set_rate(bx);
        return false;
    }

    // DMA3 078B: direct output of one block of BX bytes from CS:0263:0264 (single cycle, DSP
    // 40h time constant CS:0283, 14h length). Returns ZF of the original (true = failed or 0).
    bool direct_block(std::uint16_t bx)
    {
        sb(0x0282, 0);
        std::uint16_t dx = w(0x06A3);
        out(0x0A, static_cast<std::uint8_t>(4 | dx));
        out(0x0C, 0);
        out(0x0B, static_cast<std::uint8_t>(0x48 | dx));
        dx = static_cast<std::uint16_t>(dx << 1);
        const std::uint16_t ax = w(0x0264);
        out(dx, static_cast<std::uint8_t>(ax));
        out(dx, static_cast<std::uint8_t>(ax >> 8));
        const std::uint32_t sum = static_cast<std::uint32_t>(ax) + bx;
        sw(0x0264, static_cast<std::uint16_t>(sum));
        ++dx;
        out(0x0C, static_cast<std::uint8_t>(ax >> 8)); // AL = high byte from before
        --bx;
        out(dx, static_cast<std::uint8_t>(bx));
        out(dx, static_cast<std::uint8_t>(bx >> 8));
        out(b(0x06A2), b(0x0263)); // DH = 0 (count port < 8)
        sb(0x0263, static_cast<std::uint8_t>(b(0x0263) + (sum >> 16)));
        out(0x0A, b(0x06A3));
        dx = w(0x0260);
        bool ok = dsp_wait(dx, 0);
        if (ok) {
            out(dx, 0x40);
            ok = dsp_wait(dx, 0);
        }
        if (ok) {
            out(dx, b(0x0283));
            ok = dsp_wait(dx, 0);
        }
        if (ok) {
            out(dx, 0x14);
            ok = dsp_wait(dx, 0x1000);
        }
        if (ok) {
            out(dx, static_cast<std::uint8_t>(bx));
            ok = dsp_wait(dx, 0x1000);
        }
        if (ok) {
            out(dx, static_cast<std::uint8_t>(bx >> 8));
            sb(0x1A32, 1);
            sb(0x1A36, 1);
            return static_cast<std::uint16_t>(bx + 1) == 0;
        }
        sb(0x1A32, 0); // 0837
        sb(0x1A36, 0);
        return true;
    }

    // DMA3 0843: start a sample directly (no mixing): SM8 at DS:SI (`smp`), AX repeats,
    // DX/CX = CS:1A38/1A3A (lengths of the first/next blocks in periods). true = CF (failed).
    bool direct_start(FarPtr smp, std::uint16_t ax, std::uint16_t dx, std::uint16_t cx)
    {
        std::uint16_t si = static_cast<std::uint16_t>(smp.off + 6);
        cli();
        if (ax == 0xFFFF)
            ax = 0xFFFE; // cmp ax, -1; adc ax, -1
        sw(0x1A30, ax);
        ax = x.mem.u16(smp.seg, si);
        si = static_cast<std::uint16_t>(si + 2);
        sw(0x0266, ax);
        sw(0x0270, ax);
        std::uint16_t bx = x.mem.u16(smp.seg, si); // period
        si = static_cast<std::uint16_t>(si + 2);
        ax = 0xFFFF;
        if (dx < bx)
            ax = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16 | 0xFFFF) / bx);
        if (ax >= w(0x0266))
            ax = w(0x0266);
        sw(0x0274, ax);
        ax = 0xFFFF;
        if (cx < bx)
            ax = static_cast<std::uint16_t>((static_cast<std::uint32_t>(cx) << 16 | 0xFFFF) / bx);
        sw(0x026A, ax);
        if (bx > 0xFF)
            bx = 0xFF;
        sb(0x0283, b(static_cast<std::uint16_t>(bx + 0x60))); // time constant per period
        bx = w(0x0274);
        std::uint16_t lin;
        std::uint8_t page;
        if (x.mem.u8(smp.seg, static_cast<std::uint16_t>(si - 5)) == 0xFF) { // volume < 0: +0A = linear address
            lin = x.mem.u16(smp.seg, si);
            page = static_cast<std::uint8_t>(x.mem.u16(smp.seg, static_cast<std::uint16_t>(si + 2)));
        } else {
            const std::uint32_t l = (static_cast<std::uint32_t>(smp.seg) << 4) + si;
            lin = static_cast<std::uint16_t>(l);
            page = static_cast<std::uint8_t>(l >> 16);
        }
        sb(0x0263, page);
        sb(0x026D, page);
        sw(0x0264, lin);
        sw(0x026E, lin);
        const std::uint32_t end = static_cast<std::uint32_t>(lin) + bx;
        if (end > 0x10000) // the first block ends at the 64-KiB page
            bx = static_cast<std::uint16_t>(bx - static_cast<std::uint16_t>(end));
        sw(0x0268, bx);
        sw(0x0272, bx);
        const std::int8_t st = sb8(0x1A32);
        if (st == 0) {
            sti();
            return direct_block(bx);
        }
        if (st < 0)
            sb(0x1A36, 1); // after the mixing output
        sb(0x0282, 1);     // 08FA: queued
        sw(0x1A30, static_cast<std::uint16_t>(w(0x1A30) + 1));
        sti();
        return false;
    }

    // DMA3 090A: (re)start of the mixing output – 8237 auto-init over both halves (200h byte),
    // DSP 41h rate, C6h 20h (8 bit stereo auto-init) with 100h byte per IRQ. A changed rate
    // (CS:06C6) first ends the running auto-init (DAh); the next IRQ starts anew.
    void mix_start()
    {
        cli();
        if (b(0x0697) != 0) {
            sb(0x0697, 0);
            sb(0x06C6, 0);
            if (b(0x06C5) == 0) {
                sw(0x06CA, 3);
                std::uint16_t dx = w(0x06A3);
                out(0x0A, static_cast<std::uint8_t>(4 | dx));
                out(0x0C, 0);
                out(0x0B, static_cast<std::uint8_t>(0x58 | dx));
                dx = static_cast<std::uint16_t>(dx << 1);
                out(dx, b(0x0698));
                out(dx, b(0x0699));
                ++dx;
                out(0x0C, b(0x0699));
                out(dx, 0xFF);
                out(dx, 0x01);
                out(b(0x06A2), b(0x069A));
                out(0x0A, b(0x06A3));
                dx = w(0x0260);
                const std::uint16_t rate = w(0x06A0);
                bool ok = dsp_wait(dx, 0);
                if (ok) {
                    out(dx, 0x41);
                    ok = dsp_wait(dx, 0);
                }
                if (ok) {
                    out(dx, static_cast<std::uint8_t>(rate >> 8));
                    ok = dsp_wait(dx, 0);
                }
                if (ok) {
                    out(dx, static_cast<std::uint8_t>(rate));
                    ok = dsp_wait(dx, 0x1000);
                }
                if (ok) {
                    out(dx, 0xC6);
                    ok = dsp_wait(dx, 0x1000);
                }
                if (ok) {
                    out(dx, 0x20);
                    ok = dsp_wait(dx, 0x1000);
                }
                if (ok) {
                    out(dx, 0xFF);
                    ok = dsp_wait(dx, 0x1000);
                }
                if (ok) {
                    out(dx, 0x00);
                    sb(0x06C5, 0xFF);
                    sb(0x1A36, 0xFF);
                    sb(0x1A32, 0xFF);
                    sti();
                    return;
                }
                sb(0x1A36, 0); // 0A24 (IF stays clear)
                sb(0x1A32, 0);
                return;
            }
        }
        sb(0x1A36, 0xFF); // 0913
        sb(0x1A32, 0xFF);
        if (b(0x06C6) == 0) {
            sti();
            return;
        }
        sb(0x0697, 1);
        sb(0x1D2B, 1);
        const std::uint16_t dx = w(0x0260);
        dsp_wait(dx, 0x100);
        out(dx, 0xDA);
        sb(0x06C5, 0);
        sb(0x06C6, 0);
        sti();
    }

    // DMA3 1E11: one voice into the mixing buffer (BX = voice·2, DI = CS:1420 or 1422, every
    // 4th byte). Hold element (no interpolation); step = (CS:069E:069C) / period. Original
    // behaviour: at the end of a repeated sample in the slow branch one extra value is mixed
    // (the loop counter is not decremented), see docs/modules/dma.md.
    void voice_play(std::uint16_t bx, std::uint16_t di)
    {
        inc8(0x1D2A);
        cli();
        sb(static_cast<std::uint16_t>(bx + 0x1AA6), 0);
        sw(0x1E07, w(static_cast<std::uint16_t>(bx + 0x1AE6)));
        sw(0x1E09, w(static_cast<std::uint16_t>(bx + 0x1BE6)));
        std::uint16_t si = w(static_cast<std::uint16_t>(bx + 0x1C26));
        std::uint16_t cx = w(static_cast<std::uint16_t>(bx + 0x1C66));
        std::uint16_t bp = w(static_cast<std::uint16_t>(bx + 0x1CE6));
        const std::uint16_t voice = bx; // push bx
        const FarPtr smp = x.mem.ptr(c, static_cast<std::uint16_t>(voice * 2 + 0x1B66));
        const std::uint16_t es = smp.seg;
        const std::uint16_t period = x.mem.u16(es, static_cast<std::uint16_t>(smp.off + 8));
        std::uint16_t dx = w(0x069E);
        std::uint16_t ph = 0; // BX inside the loops: phase
        std::uint16_t ax = 0;
        auto add_di = [&](std::uint16_t v) {
            sw(di, static_cast<std::uint16_t>(w(di) + v));
            di = static_cast<std::uint16_t>(di + 4);
        };
        auto mixval = [&]() -> std::uint16_t { // lodsb; sub al, 80h; cwde; imul [1E07]; DX = bits 8…23
            const auto s = static_cast<std::int8_t>(static_cast<std::uint8_t>(x.mem.u8(es, si) - 0x80));
            si = static_cast<std::uint16_t>(si + 1);
            const std::int32_t p = static_cast<std::int32_t>(s) * static_cast<std::int16_t>(w(0x1E07));
            return static_cast<std::uint16_t>(static_cast<std::uint32_t>(p) >> 8);
        };
        auto restart = [&] { // 1F0C/1F2C: sample from its beginning
            si = x.mem.u16(c, static_cast<std::uint16_t>(voice * 2 + 0x1B66));
            sw(0x1E09, x.mem.u16(es, static_cast<std::uint16_t>(si + 6)));
            si = static_cast<std::uint16_t>(si + 0x0A);
            sw(static_cast<std::uint16_t>(voice + 0x1C26), si);
            sti();
        };
        if (dx < period) {
            ax = w(0x069C);
            sti();
            const auto step = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16 | ax) / period);
            dx = bp; // last value
            bp = step;
            ph = cx;
            cx = 0x80;
            goto L1E57;
        }
        // 1EA7: sample at least as fast as the output
        if (period == 0)
            unreachable("1EA9: period 0 (original returns without pop bx)");
        ax = static_cast<std::uint16_t>(dx / period);
        if (ax - 1 != 0) {
            bp = 0xFFFF; // 1F07: ratio ≥ 2
        } else {
            dx = static_cast<std::uint16_t>(dx % period);
            bp = static_cast<std::uint16_t>((static_cast<std::uint32_t>(dx) << 16 | w(0x069C)) / period);
        }
        ph = cx; // 1EBB
        cx = 0x80;
        goto L1EC0;

    L1E57: { // slow: a new byte on carry, otherwise the last value again
        const std::uint32_t s = static_cast<std::uint32_t>(ph) + bp;
        ph = static_cast<std::uint16_t>(s);
        if (s >> 16)
            goto L1E8A;
        add_di(dx);
        if (--cx != 0)
            goto L1E57;
        goto L1E63;
    }
    L1E8A:
        dx = mixval();
        add_di(dx);
        sw(0x1E09, static_cast<std::uint16_t>(w(0x1E09) - 1));
        if (w(0x1E09) == 0)
            goto L1EE7;
        if (--cx != 0)
            goto L1E57;
        goto L1E63;
    L1EE7:
        dx = ph;
        cli();
        if (xchg8(static_cast<std::uint16_t>(voice + 0x1AA6), 0) != 0)
            goto L1E84;
        sw(static_cast<std::uint16_t>(voice + 0x1CA6), static_cast<std::uint16_t>(w(static_cast<std::uint16_t>(voice + 0x1CA6)) - 1));
        if (w(static_cast<std::uint16_t>(voice + 0x1CA6)) != 0) {
            restart(); // 1F2C
            ph = dx;
            goto L1E8A;
        }
        sw(static_cast<std::uint16_t>(voice + 0x1B26), 0x1E0B); // 1EFB
        sti();
        return;

    L1EC0: { // fast: one byte per output value, one more skipped on carry
        dx = mixval();
        add_di(dx);
        const std::uint32_t s = static_cast<std::uint32_t>(ph) + bp;
        ph = static_cast<std::uint16_t>(s);
        const std::uint16_t adv = static_cast<std::uint16_t>(s >> 16);
        si = static_cast<std::uint16_t>(si + adv);
        const std::uint16_t rem = w(0x1E09);
        sw(0x1E09, static_cast<std::uint16_t>(rem - (adv + 1)));
        if (rem <= adv + 1u)
            goto L1F49;
        if (--cx != 0)
            goto L1EC0;
        goto L1E63;
    }
    L1F49:
        dx = ph;
        cli();
        if (xchg8(static_cast<std::uint16_t>(voice + 0x1AA6), 0) == 0) {
            sw(static_cast<std::uint16_t>(voice + 0x1CA6), static_cast<std::uint16_t>(w(static_cast<std::uint16_t>(voice + 0x1CA6)) - 1));
            if (w(static_cast<std::uint16_t>(voice + 0x1CA6)) != 0) {
                restart(); // 1F0C
                ph = dx;
                if (--cx != 0)
                    goto L1EC0;
                goto L1E63;
            }
            sw(static_cast<std::uint16_t>(voice + 0x1B26), 0x1E0B);
        }
        sti();
        return;

    L1E63:
        cx = ph;
        cli();
        if (xchg8(static_cast<std::uint16_t>(voice + 0x1AA6), 0) == 0) {
            sw(static_cast<std::uint16_t>(voice + 0x1C26), si);
            sw(static_cast<std::uint16_t>(voice + 0x1C66), cx);
            sw(static_cast<std::uint16_t>(voice + 0x1CE6), dx);
            sw(static_cast<std::uint16_t>(voice + 0x1BE6), w(0x1E09));
        }
    L1E84:
        sti();
    }

    // DMA3 1D83: mix all voices (handlers CS:1B26[v]) into CS:1420 and write the next half
    // (06CE), or silence (071E) and CS:1A36 = 0 when nothing plays. Reentry only marks
    // CS:1D82 (mix again).
    void mixer()
    {
        inc8(0x1D81);
        if (b(0x1D81) != 0) {
            sb(0x1D82, 1);
            dec8(0x1D81);
            return;
        }
        for (std::uint16_t i = 0; i < 0x200; i += 2)
            sw(static_cast<std::uint16_t>(0x1420 + i), 0);
        sb(0x1D2A, b(0x26C0));
        for (;;) {
            sti(); // 1DA1
            auto bx = static_cast<std::uint16_t>(w(0x1A62) << 1);
            for (;;) {
                bx = static_cast<std::uint16_t>(bx - 2);
                if (bx & 0x8000)
                    break;
                if (b(static_cast<std::uint16_t>(bx + 0x1A66)) == 0)
                    continue;
                const auto di = static_cast<std::uint16_t>((bx & 2) + 0x1420);
                const std::uint16_t h = w(static_cast<std::uint16_t>(bx + 0x1B26));
                switch (h) {
                case 0x1E0B: // orig: DMA3 1E0B – free voice
                    sb(static_cast<std::uint16_t>(bx + 0x1AA6), 0);
                    break;
                case 0x1E11:
                    voice_play(bx, di);
                    break;
                default: // 1F69: stream voice with a far callback (CS:1A44), only after entry 18A
                    unreachable("voice handler not ported");
                }
            }
            if (b(0x1D2A) != 0) {
                sb(0x1A36, 0xFF);
                out_mix();
                sb(0x1D82, 0);
                dec8(0x1D81);
                return;
            }
            out_silence();
            cli();
            if (xchg8(0x1D82, 0) != 0)
                continue;
            sb(0x1A36, 0);
            dec8(0x1D81);
            sti();
            return;
        }
    }

    // DMA3 1FBA: per buffer IRQ while mixing – restart if needed (090A), mix (1D83). Overload
    // (CS:1A37, a further IRQ during the mixing): after 32 times rate down (074E); at the
    // minimum the voice search 2002…2029, whose write goes to CS:1A64 (BX = −2 after the
    // loop) instead of the found voice – original behaviour.
    void mix_irq()
    {
        inc8(0x1FB7);
        if (b(0x1FB7) != 0) {
            sb(0x1A37, 1);
            dec8(0x1FB7);
            return;
        }
        bool restart = true;
        for (;;) {
            if (restart)
                mix_start();
            sti(); // 1FC4
            mixer();
            cli();
            if (xchg8(0x1A37, 0) == 0) {
                sb(0x1FB8, 0);
                dec8(0x1FB7);
                return;
            }
            inc8(0x1FB8);
            restart = true;
            if (b(0x1FB8) < 0x20)
                continue;
            if (!rate_down()) {
                sb(0x1FB8, 0x10);
                continue;
            }
            std::uint8_t al = 0xFF; // 2002
            std::uint16_t dx = 0xFFFF;
            auto bx = static_cast<std::uint16_t>(w(0x1A62) - 1);
            if (!(bx & 0x8000)) {
                bx = static_cast<std::uint16_t>(bx << 1);
                do {
                    if (b(static_cast<std::uint16_t>(bx + 0x1A66)) == static_cast<std::uint8_t>(bx >> 8) &&
                        b(static_cast<std::uint16_t>(bx + 0x1A67)) < al) {
                        al = b(static_cast<std::uint16_t>(bx + 0x1A67));
                        dx = bx;
                    }
                    bx = static_cast<std::uint16_t>(bx - 2);
                } while (!(bx & 0x8000));
                if (!(dx & 0x8000))
                    sb(static_cast<std::uint16_t>(bx + 0x1A66), static_cast<std::uint8_t>(dx >> 8));
            }
            sb(0x1FB8, 0);
            restart = false;
        }
    }

    // DMA3 0A49: buffer interrupt of the card (IRQ handler). The original switches to its own
    // stack CS:068A (SS:SP saved at CS:0692) – the port does not write that stack.
    void irq()
    {
        cli();
        if (b(0x06CB) != 0) {
            const auto al = static_cast<std::uint8_t>(in(0x08) & b(0x06C8));
            sb(0x06C7, al);
            if (al == 0)
                sb(0x06CB, 0x7F);
        }
        in(static_cast<std::uint16_t>(w(0x0260) + 2));
        if (b(0x027C) >= 8)
            out(0xA0, 0x20);
        out(0x20, 0x20);
        const std::int8_t st = sb8(0x1A36);
        if (st < 0) {
            sb(0x1A32, static_cast<std::uint8_t>(st));
            inc8(0x0696);
            if (b(0x0696) != 0) {
                sb(0x1A37, 1);
                dec8(0x0696);
                return;
            }
            if (sb8(0x06CB) > 0 && b(0x06C7) != 0) {
                sb(0x06CB, 0);
                sw(0x068C, w(0x068E));
            }
            sw(0x06CA, static_cast<std::uint16_t>(w(0x06CA) - 1));
            mix_irq();
            dec8(0x0696);
            return;
        }
        if (st == 0) { // 0B04
            sb(0x06CB, 0);
            if (b(0x06C5) != 0) {
                end_auto();
                return;
            }
            direct_done();
            return;
        }
        sb(0x1A32, static_cast<std::uint8_t>(st)); // 0B46: direct output, next part
        if (b(0x06C5) != 0) {
            end_auto();
            return;
        }
        std::uint16_t bx = static_cast<std::uint16_t>(w(0x0266) - w(0x0268));
        if (bx == 0 || b(0x0282) != 0) {
            direct_done();
            return;
        }
        sw(0x0266, bx);
        std::uint16_t ax = w(0x026A);
        const std::uint16_t c1 = static_cast<std::uint16_t>(bx - ax);
        bool near_end = bx < ax || c1 < ax;
        if (!near_end) {
            bx = ax;
            const std::uint32_t s1 = static_cast<std::uint32_t>(ax) + w(0x0264);
            ax = static_cast<std::uint16_t>(s1);
            if (s1 >> 16) {
                bx = static_cast<std::uint16_t>(bx - ax); // 0B88
            } else {
                const std::uint32_t s2 = static_cast<std::uint32_t>(ax) + bx;
                ax = static_cast<std::uint16_t>(s2);
                if ((s2 >> 16) && ax != 0) {
                    bx = static_cast<std::uint16_t>(bx << 1);
                    bx = static_cast<std::uint16_t>(bx - ax);
                }
            }
        } else { // 0B98
            const std::uint32_t s = static_cast<std::uint32_t>(bx) + w(0x0264);
            ax = static_cast<std::uint16_t>(s);
            if (s >> 16)
                bx = static_cast<std::uint16_t>(bx - ax);
        }
        sw(0x0268, bx); // 0B8A
        sti();
        direct_block(bx);
    }
    void end_auto() // 0B11: end the auto-init output (DSP DAh)
    {
        sb(0x06C5, 0);
        const std::uint16_t dx = w(0x0260);
        dsp_wait(dx, 0x64);
        out(dx, 0xDA);
    }
    void direct_done() // 0B27: sample done – repeat (CS:1A30) or end (callback CS:1A3C)
    {
        sb(0x0282, 0);
        if (w(0x1A30) != 0) { // 0BA3
            sw(0x1A30, static_cast<std::uint16_t>(w(0x1A30) - 1));
            sw(0x0264, w(0x026E));
            sb(0x0263, b(0x026D));
            const std::uint16_t bx = w(0x0272);
            sw(0x0268, bx);
            sw(0x0266, w(0x0270));
            sti();
            direct_block(bx);
            return;
        }
        sb(0x1A32, 0);
        sb(0x1A36, 0);
        callback();
    }

    // DMA3 2034: make the output run after a change (mix at once if it is idle).
    void kick()
    {
        cli();
        const std::int8_t st = sb8(0x1A32);
        auto set_running = [&] { // 2053
            sb(0x1D2A, 1);
            sb(0x1A32, 0xFF);
            sb(0x1A36, 0xFF);
            sti();
        };
        if (st < 0) {
            if (sb8(0x1A36) >= 0) {
                sb(0x1D2A, 1);
                sb(0x1D2B, 1);
            }
            set_running();
            return;
        }
        if (st == 0) {
            if (sb8(0x1A36) < 0) {
                set_running();
                return;
            }
            if (b(0x1A36) == 0) {
                sb(0x1D2A, 1);
                sb(0x1D2B, 1);
                mixer();
                mix_irq(); // 2080
                sti();
                return;
            }
        }
        sb(0x1D2A, 1); // 2085
        sb(0x1D2B, 1);
        sti();
        mixer();
        cli();
        if (b(0x1A36) == 0) {
            mix_irq();
            sti();
            return;
        }
        sb(0x1A36, 0xFF);
        sti();
    }

    // DMA3 25AE: all voices free
    void stop_voices()
    {
        auto bx = static_cast<std::uint16_t>(w(0x1A62) - 1);
        if (bx & 0x8000)
            return;
        bx = static_cast<std::uint16_t>(bx << 1);
        do {
            sw(static_cast<std::uint16_t>(bx + 0x1B26), 0x1E0B);
            sb(static_cast<std::uint16_t>(bx + 0x1AA6), 1);
            bx = static_cast<std::uint16_t>(bx - 2);
        } while (!(bx & 0x8000));
    }

    // DMA3 2490: before a new sound – stop a direct output, tell other modules (0204h)
    void sfx_prepare()
    {
        x.timer_watchdog();
        if (sb8(0x1A36) > 0) {
            stop_voices();
            stop_flags();
        }
        R r;
        r.bx = static_cast<std::uint16_t>(b(0x0262) << 8 | 4);
        r.cx = 0;
        r.ax = w(0x0260);
        x.psm_service(r);
    }

    // DMA3 24B6: play SM8 at DS:SI with AX repeats – mixed in the next free sound voice
    // (CS:1620 round robin, 2…CS:1622) or directly (volume ≤ 0, or only one voice).
    std::uint16_t sfx_start(FarPtr smp, std::uint16_t ax)
    {
        if (smp.seg == 0 && smp.off == 0)
            return 0;
        auto direct = [&]() -> std::uint16_t { // 24D2
            if (direct_start(smp, ax, w(0x1A38), w(0x1A3A)))
                return 0;
            sb(0x1A32, 1);
            return 0xFFFF;
        };
        const auto vol = static_cast<std::int16_t>(x.mem.u16(smp.seg, static_cast<std::uint16_t>(smp.off + 4)));
        if (vol <= 0 || (sb8(0x1A36) >= 0 && w(0x1622) == 2))
            return direct();
        std::uint16_t bx = w(0x1620); // 24EF
        const std::uint16_t first = bx;
        bool found = false;
        do {
            if (b(static_cast<std::uint16_t>(bx + 0x1A66)) != 0 && w(static_cast<std::uint16_t>(bx + 0x1B26)) == 0x1E0B) {
                found = true;
                break;
            }
            if (bx >= w(0x1622))
                bx = 0;
            bx = static_cast<std::uint16_t>(bx + 2);
        } while (bx != first);
        if (!found && b(static_cast<std::uint16_t>(bx + 0x1A66)) == 0) { // 2516: all busy
            bx = static_cast<std::uint16_t>((bx & 0xFF00) | 2);
            if (b(static_cast<std::uint16_t>(bx + 0x1A66)) == 0)
                return direct();
        }
        std::uint16_t cx = bx; // 2528
        if (cx >= w(0x1622))
            cx = 0;
        sw(0x1620, static_cast<std::uint16_t>(cx + 2));
        cx = 0x100;
        if (x.mem.u16(smp.seg, static_cast<std::uint16_t>(smp.off + 4)) == cx)
            cx = w(0x1D28);
        sw(static_cast<std::uint16_t>(bx + 0x1AE6), cx);
        ++ax;
        cli();
        sw(static_cast<std::uint16_t>(bx + 0x1CA6), ax);
        sw(static_cast<std::uint16_t>(bx + 0x1CE6), 0);
        sw(static_cast<std::uint16_t>(bx + 0x1C66), 0xFFFF);
        sb(static_cast<std::uint16_t>(bx + 0x1AA6), 0xFF);
        x.mem.set_ptr(c, static_cast<std::uint16_t>(bx * 2 + 0x1B66), smp);
        sw(static_cast<std::uint16_t>(bx + 0x1BE6), x.mem.u16(smp.seg, static_cast<std::uint16_t>(smp.off + 6)));
        sw(static_cast<std::uint16_t>(bx + 0x1C26), static_cast<std::uint16_t>(smp.off + 0x0A));
        sw(static_cast<std::uint16_t>(bx + 0x1B26), 0x1E11);
        sb(0x1D2A, 1);
        for (;;) { // 2590
            cli();
            if (sb8(0x1A36) < 0)
                break;
            if (b(0x1A36) == 0 && sb8(0x1A32) < 0) { // output still draining: wait for its IRQ
                wait_irq();
                continue;
            }
            kick();
            break;
        }
        sti();
        return 0xFFFF;
    }

    // DMA3 28F4: back to the sound voices only (MDH voices CS:1A64… freed)
    void mdh_voices_off()
    {
        const bool if_saved = x.io_if_state();
        cli();
        const std::uint16_t bx0 = w(0x1A64);
        const auto ax = static_cast<std::uint16_t>(w(0x1A62) - bx0);
        sb(0x26C0, static_cast<std::uint8_t>(ax >> 8));
        if (w(0x1A62) > bx0) {
            sw(0x1A62, bx0);
            auto bx = static_cast<std::uint16_t>(bx0 << 1);
            for (std::uint16_t n = ax; n != 0; --n, bx = static_cast<std::uint16_t>(bx + 2)) {
                sb(static_cast<std::uint16_t>(bx + 0x1AA6), static_cast<std::uint8_t>(ax));
                sb(static_cast<std::uint16_t>(bx + 0x1A66), static_cast<std::uint8_t>(ax >> 8));
                sw(static_cast<std::uint16_t>(bx + 0x1B26), 0x1E0B);
            }
        }
        x.io_if(if_saved);
    }

    // DMA3 29B6: start of the sample part (MDH, set by entry 21): one voice per entry from
    // CS:1A64, levels, priorities, samples; CX = fade factor. true = CF (no MDH).
    bool mdh_start(std::uint16_t cx)
    {
        sb(0x26C0, 0);
        mdh_voices_off();
        const FarPtr mdh = x.mem.ptr(c, 0x26B4);
        if (mdh.seg == 0 && mdh.off == 0) {
            sw(0x1A62, w(0x1A64));
            return true;
        }
        auto mw = [&](std::uint16_t o) { return x.mem.u16(mdh.seg, static_cast<std::uint16_t>(mdh.off + o)); };
        std::uint16_t ax = mw(8);
        std::uint16_t di = static_cast<std::uint16_t>(ax + w(0x1A64));
        cli();
        sw(0x1A62, di);
        ax = static_cast<std::uint16_t>((ax - 1) << 1);
        di = static_cast<std::uint16_t>((di - 1) << 1);
        std::uint16_t bx = static_cast<std::uint16_t>(ax << 1);
        auto bp = static_cast<std::int16_t>(bx);
        bx = static_cast<std::uint16_t>(bx << 1);
        do {
            sw(static_cast<std::uint16_t>(di + 0x1B26), 0x1E0B);
            sb(static_cast<std::uint16_t>(di + 0x1A66), 0);
            sb(static_cast<std::uint16_t>(di + 0x1AA6), 1);
            sb(static_cast<std::uint16_t>(di + 0x1A67), x.mem.u8(mdh.seg, static_cast<std::uint16_t>(mdh.off + bx + 0x0B)));
            const auto ubp = static_cast<std::uint16_t>(bp);
            sw(static_cast<std::uint16_t>(ubp + 0x2650), mw(static_cast<std::uint16_t>(bx + 0x0E)));
            sw(static_cast<std::uint16_t>(ubp + 0x2652), mw(static_cast<std::uint16_t>(bx + 0x10)));
            sw(static_cast<std::uint16_t>(ubp + 0x2692), cx);
            const FarPtr tab = x.mem.ptr(c, 0x26B0);
            const auto slot = static_cast<std::uint16_t>(mw(static_cast<std::uint16_t>(bx + 0x0C)) << 2);
            const FarPtr smp = x.mem.ptr(tab.seg, static_cast<std::uint16_t>(tab.off + slot));
            if (smp.seg != 0 || smp.off != 0) {
                x.mem.set_ptr(c, static_cast<std::uint16_t>((di << 1) + 0x1B66), smp);
                x.mem.set_ptr(c, static_cast<std::uint16_t>(ubp + 0x2670), smp);
                sb(static_cast<std::uint16_t>(ubp + 0x2690), 2);
                sb(static_cast<std::uint16_t>(di + 0x1A66), 0x0A);
            }
            di = static_cast<std::uint16_t>(di - 2);
            bx = static_cast<std::uint16_t>(bx - 8);
            bp = static_cast<std::int16_t>(bp - 4);
        } while (bp >= 0);
        x.mem.set_ptr(c, 0x26BC, {static_cast<std::uint16_t>(mdh.off + mw(6)), mdh.seg});
        sb(0x26C0, 1);
        if (b(0x1A36) != 0) {
            sti();
            return false;
        }
        while (sb8(0x1A32) < 0) // 2A88: output still draining
            wait_irq();
        cli();
        kick();
        sti();
        return false;
    }

    // DMA3 27F2: events of the sample part up to the next wait (AL ≠ 0: seeking, triggers are
    // skipped). Returns the wait in rows (0 = end).
    std::uint16_t mdh_events(std::uint8_t seek)
    {
        sb(0x26C1, seek);
        FarPtr p = x.mem.ptr(c, 0x26BC);
        for (;;) { // 2804
            std::uint8_t al = x.mem.u8(p.seg, p.off);
            p.off = static_cast<std::uint16_t>(p.off + 1);
            const std::uint8_t st = b(0x26C0);
            if (st < 1)
                return 0; // 27EA
            std::uint16_t ax;
            if (st == 1) {
                if (al & 0x80) { // 2828
                    if (al & 0x40) {
                        ax = static_cast<std::uint16_t>((al & 0x3F) << 8 | x.mem.u8(p.seg, p.off));
                        p.off = static_cast<std::uint16_t>(p.off + 1);
                    } else {
                        ax = static_cast<std::uint16_t>((al << 1) & 0x7F);
                    }
                    x.mem.set_ptr(c, 0x26BC, p); // 281E
                    return ax;
                }
                if (al & 0x40) { // 01xxxxxx: one row, then the byte again as an event
                    p.off = static_cast<std::uint16_t>(p.off - 1);
                    sb(0x26C0, 2);
                    x.mem.set_ptr(c, 0x26BC, p);
                    return 1;
                }
                al = static_cast<std::uint8_t>(al << 1);
            } else { // 2837
                sb(0x26C0, 1);
                al = static_cast<std::uint8_t>((al << 1) & 0x7E);
            }
            if (al > 0x40) // 28B2 → 29B0 with a near ret onto the pushed BP
                unreachable("2842: event 21h…3Fh (original returns to a wrong address)");
            if (al == 0x40) { // 2899: 20h, then 00h = end
                const std::uint8_t n = x.mem.u8(p.seg, p.off);
                p.off = static_cast<std::uint16_t>(p.off + 1);
                if (n >= 1)
                    unreachable("289E: 20h with argument ≥ 1 (original returns to a wrong address)");
                mdh_voices_off(); // 29B0, then back to 2804: 26C0 = 0 ends the loop
                continue;
            }
            if (b(0x26C1) != 0)
                continue; // seeking
            al = static_cast<std::uint8_t>(al >> 1);
            const std::uint16_t lvl = al & 3;
            const std::uint16_t di = al & 0x1C; // sample · 4
            const std::uint8_t v = b(static_cast<std::uint16_t>(lvl + di + 0x2650));
            sb(static_cast<std::uint16_t>(di + 0x2691), v);
            const std::uint32_t prod = static_cast<std::uint32_t>(v) * w(static_cast<std::uint16_t>(di + 0x2692));
            ax = static_cast<std::uint16_t>(static_cast<std::uint16_t>(prod >> 8) << (b(0x0284) & 0x1F));
            const auto bx = static_cast<std::uint16_t>((w(0x1A64) << 1) + (di >> 1));
            sw(static_cast<std::uint16_t>(bx + 0x1AE6), ax);
            const auto h = static_cast<std::int8_t>(b(static_cast<std::uint16_t>(di + 0x2690)));
            if (h == 0) { // 2971: voice off
                sw(static_cast<std::uint16_t>(bx + 0x1B26), 0x1E0B);
            } else if (h == 2) { // 2978: voice starts the sample
                cli();
                sw(static_cast<std::uint16_t>(bx + 0x1CE6), 0);
                sw(static_cast<std::uint16_t>(bx + 0x1C66), 0xFFFF);
                sw(static_cast<std::uint16_t>(bx + 0x1CA6), 1);
                const FarPtr smp = x.mem.ptr(c, static_cast<std::uint16_t>(di + 0x2670));
                sw(static_cast<std::uint16_t>(bx + 0x1BE6), x.mem.u16(smp.seg, static_cast<std::uint16_t>(smp.off + 6)));
                sw(static_cast<std::uint16_t>(bx + 0x1C26), static_cast<std::uint16_t>(smp.off + 0x0A));
                sw(static_cast<std::uint16_t>(bx + 0x1B26), 0x1E11);
                sb(static_cast<std::uint16_t>(bx + 0x1AA6), 1);
                sti();
            } else {
                unreachable("2895: sample state not 0/2");
            }
        }
    }

    // DMA3 2932: fade factor CX for sample BX·4 (voice DI·2); returns the old one
    std::uint16_t fade_one(std::uint16_t bx, std::uint16_t di, std::uint16_t cx)
    {
        if (b(static_cast<std::uint16_t>(bx + 0x2690)) == 0)
            return 0x100;
        if (cx > 0x100)
            return w(static_cast<std::uint16_t>(bx + 0x2692));
        const std::uint16_t old = w(static_cast<std::uint16_t>(bx + 0x2692));
        sw(static_cast<std::uint16_t>(bx + 0x2692), cx);
        const std::uint32_t prod = static_cast<std::uint32_t>(b(static_cast<std::uint16_t>(bx + 0x2691))) * cx;
        sw(static_cast<std::uint16_t>(di + 0x1AE6),
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(prod >> 8) << (b(0x0284) & 0x1F)));
        return old;
    }

    // DMA3 28B5: fade (CX < 100h: through the table CS:26C2), AX = sample or < 0 for all
    std::uint16_t fade(std::uint16_t ax, std::uint16_t cx)
    {
        if (cx < 0x100)
            cx = b(static_cast<std::uint16_t>(cx + 0x26C2));
        if (!(ax & 0x8000)) {
            const auto di = static_cast<std::uint16_t>((ax + w(0x1A64)) << 1);
            return fade_one(static_cast<std::uint16_t>(ax << 2), di, cx);
        }
        std::uint16_t bx = 0x1C;
        auto di = static_cast<std::uint16_t>((w(0x1A64) << 1) + 0x0E);
        std::uint16_t r = 0;
        for (;;) {
            r = fade_one(bx, di, cx);
            di = static_cast<std::uint16_t>(di - 2);
            const auto bl = static_cast<std::uint8_t>(bx - 4);
            bx = static_cast<std::uint16_t>((bx & 0xFF00) | bl);
            if (bl & 0x80)
                break;
        }
        return r;
    }

    // DMA3 27C8: music callback of the MUS module (BX = function)
    void music_callback(R& r)
    {
        switch (r.bx) {
        case 0: // 27D5
            mdh_voices_off();
            return;
        case 2: // 27D9
            sb(0x26C1, static_cast<std::uint8_t>(r.ax));
            r.ax = mdh_start(r.cx) ? 0 : 1;
            return;
        case 4: // 27F2
            r.ax = mdh_events(static_cast<std::uint8_t>(r.ax));
            return;
        case 6: // 28B5
            r.ax = fade(r.ax, r.cx);
            return;
        default:
            unreachable("27C8: function not 0/2/4/6");
        }
    }

    // DMA3 2479 (entry 17): play a sound (SM8, repeats)
    std::uint16_t play_sfx(FarPtr smp, std::uint16_t reps)
    {
        sfx_prepare();
        return sfx_start(smp, reps);
    }

    // DMA3 25CB (entry 18): stop all sounds; argument ≠ 0: wait until the output stopped
    std::uint16_t stop_sfx(std::uint16_t wait)
    {
        x.timer_watchdog();
        stop_voices();
        stop_flags();
        if (wait != 0) {
            for (;;) {
                const std::uint16_t ax = stop_poll();
                if (static_cast<std::uint8_t>(ax) == static_cast<std::uint8_t>(ax >> 8))
                    break;
                x.timer_watchdog();
            }
        }
        return 0xFFFF;
    }

    // DMA3 2A9A (entry 21): sample part of the piece – sample table (far) and MDH block (far)
    std::uint16_t set_mdh(FarPtr table, FarPtr mdh)
    {
        mdh_voices_off();
        std::uint16_t ax = 0;
        bool ok = (mdh.seg != 0 || mdh.off != 0) && (table.seg != 0 || table.off != 0) &&
                  x.mem.u16(mdh.seg, mdh.off) == 0x444D &&
                  x.mem.u16(mdh.seg, static_cast<std::uint16_t>(mdh.off + 2)) == 0x0048 &&
                  static_cast<std::uint16_t>(x.mem.u16(mdh.seg, static_cast<std::uint16_t>(mdh.off + 8)) - 1) <= 7;
        cli();
        if (ok) {
            sb(0x26C0, 0);
            sw(0x1A62, w(0x1A64));
            x.mem.set_ptr(c, 0x26B4, mdh);
            x.mem.set_ptr(c, 0x26B0, table);
            ax = 1;
        } else {
            sw(0x26B6, 0);
            sw(0x26B4, 0);
            sw(0x26B2, 0);
            sw(0x26B0, 0);
        }
        sti();
        return ax;
    }

    // DMA3 23E1 (entry 22): sound volume (1…2000h after the shift CS:0284), returns the old
    std::uint16_t sfx_volume(std::uint16_t v)
    {
        const std::uint8_t cl = b(0x0284) & 0x1F;
        auto bx = static_cast<std::uint16_t>(v << cl);
        const auto ax = static_cast<std::uint16_t>(w(0x1D28) >> cl);
        bx = static_cast<std::uint16_t>(bx - 1);
        if (bx <= 0x2000)
            sw(0x1D28, static_cast<std::uint16_t>(bx + 1));
        return ax;
    }

    // DMA3 132D (entry 24): quality in % → rate 11025…22050 Hz (just below multiples of 256
    // rounded up at four places); returns the old quality.
    std::uint16_t quality(std::uint16_t q)
    {
        std::uint16_t old = 100;
        std::uint16_t dx = w(0x06A0);
        if (dx < 0x5622) {
            dx = static_cast<std::uint16_t>(dx - 0x2B11);
            if (static_cast<std::uint16_t>(w(0x06A0)) > 0x2B11)
                old = static_cast<std::uint16_t>(static_cast<std::uint32_t>(dx) * 100 / 0x2B11);
            else
                old = 0;
        }
        std::uint16_t ax;
        if (q >= 100)
            ax = 0x5622;
        else
            ax = static_cast<std::uint16_t>(static_cast<std::uint32_t>(q) * 0x2B11 / 100 + 0x2B11);
        if (ax == w(0x06A0))
            return old;
        std::uint16_t bx = ax;
        const auto bh = static_cast<std::uint8_t>(bx >> 8), bl = static_cast<std::uint8_t>(bx);
        if ((bh == 0x2C && bl >= 0x86) || (bh == 0x37 && bl >= 0xA7) || (bh == 0x42 && bl >= 0xC9) ||
            (bh == 0x4D && bl >= 0xEA))
            bx = static_cast<std::uint16_t>((bh + 1) << 8);
        cli();
        set_rate(bx);
        sti();
        return old;
    }
};

} // namespace

// ---------------------------------------------------------------- XP01 2975 side

// orig: XP01 2975:0469 psm_dma_init(module, port, a7, dma, voices) – shut down a linked DMA
// module, link the new one (stub header 2975:03D2, CS:03D0 = DS after linking), entry 0 with
// the 6 words; on failure unlink again. Returns entry 0's AX.
std::uint16_t Program::psm_dma_init(FarPtr module, std::uint16_t port, std::uint16_t a7, std::uint16_t dma,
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
void Program::psm_dma_shutdown()
{
    if (mem.u16(kSeg2975, 0x03D0) == 0)
        return;
    snd_stub(0x03E6, {});
    psm_unlink_stubs(kDmaStubs);
    mem.set16(kSeg2975, 0x03D0, 0);
}

std::uint32_t Program::dma_entry(std::uint16_t c, std::uint16_t off, const std::vector<std::uint16_t>& args)
{
    Dma d{*this, c};
    auto arg = [&](std::size_t i) -> std::uint16_t { return i < args.size() ? args[i] : 0; };
    switch (off) {
    case 0x0FBE: // orig: DMA3 0FBE init
        return d.init(arg(2), arg(4), arg(5));
    case 0x1240: // orig: DMA3 1240 shutdown
        d.shutdown();
        return 0;
    case 0x2479: // orig: DMA3 2479 play_sfx (entry 17)
        return d.play_sfx({arg(0), arg(1)}, arg(2));
    case 0x25CB: // orig: DMA3 25CB stop_sfx (entry 18)
        return d.stop_sfx(arg(0));
    case 0x2A9A: // orig: DMA3 2A9A set_mdh (entry 21)
        return d.set_mdh({arg(0), arg(1)}, {arg(2), arg(3)});
    case 0x23E1: // orig: DMA3 23E1 sfx_volume (entry 22)
        return d.sfx_volume(arg(0));
    case 0x132D: // orig: DMA3 132D quality (entry 24)
        return d.quality(arg(0));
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
void Program::dma_service(std::uint16_t c, DrvRegs& r)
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

// orig: DMA3 0A49 – buffer interrupt of the card
void Program::dma_irq(std::uint16_t c)
{
    Dma d{*this, c};
    d.irq();
}

// orig: DMA3 27C8 – music callback for the MUS module (BX = function 0/2/4/6)
void Program::dma_music_callback(std::uint16_t c, DrvRegs& r)
{
    Dma d{*this, c};
    d.music_callback(r);
}

// orig: DMA3 0D14…0D4F – IRQ handlers of the IRQ search: hit bit to CS:0D12 (master) or
// CS:0D13 (slave), acknowledge at the DSP, EOI.
void Program::dma_isr(std::uint16_t c, std::uint16_t off)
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

void Program::attach_pchw(core::PcHw* hw)
{
    pchw = hw;
    if (hw)
        hw->pic.on_irq = [this](std::uint8_t v) { irq_dispatch(v); };
}

std::uint8_t Program::io_in(std::uint16_t port)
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

void Program::io_out(std::uint16_t port, std::uint8_t v)
{
    if (!pchw)
        throw std::logic_error("io_out without emulated hardware");
    if (pit)
        pchw->sb.set_now(pit->elapsed());
    if (hw_devlog)
        hw_devlog(4, port, v, 0);
    pchw->out(port, v);
}

void Program::io_if(bool on)
{
    if (pchw)
        pchw->pic.set_if(on);
}

bool Program::io_if_state() const { return pchw ? pchw->pic.if_flag() : true; }

// An interrupt from the emulated PIC: the handler in the vector table (only ported handlers).
void Program::irq_dispatch(std::uint8_t vector)
{
    if (hw_devlog)
        hw_devlog(6, vector, 0, 0);
    const FarPtr h = mem.ptr(0, static_cast<std::uint16_t>(vector * 4));
    DrvRegs r;
    drv_far_call(h, r);
}

std::uint16_t Program::bios_tick_read()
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
