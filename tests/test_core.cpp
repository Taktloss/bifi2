// Bi-Fi 2 source port – tests for the core (virtual PIT).
// Expected values: docs/modules/timer.md (rules of XP01 29C8:0A3F, measurements in DOSBox-X).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vtime.h"
#include "test.h"

#include <vector>

using namespace bifi::core;

TEST("vpit counter rules per IRQ (period 2386)")
{
    VirtualPit pit;
    TimerCounters c{};
    pit.set_base_rate(0x0952);
    pit.set_counters(&c);
    pit.advance(0x0952); // first IRQ: all remainders start at 0 -> every counter steps at once
    CHECK_EQ(c[0], 2);   // 2386 = 2 * 1193
    CHECK_EQ(c[1], 1);
    CHECK_EQ(c[4], 1);
    CHECK_EQ(c[8], 0);
    for (int i = 1; i < 5; ++i)
        pit.advance(0x0952);
    CHECK_EQ(c[0], 10);
    CHECK_EQ(c[4], 1); // 5 * 2386 = 11930: next 1/100 step exactly at IRQ 6
    pit.advance(0x0952);
    CHECK_EQ(c[4], 2);
}

TEST("vpit long run matches the exact rates")
{
    VirtualPit pit;
    TimerCounters c{};
    pit.set_base_rate(0x0952);
    pit.set_counters(&c);
    const std::uint64_t ticks = 10ull * kPitHz; // 10 s
    pit.advance(ticks);
    const std::uint64_t irqs = ticks / 0x0952;
    const std::uint64_t t = irqs * 0x0952; // ticks covered by IRQs
    // ceil(t / step): each counter increments as soon as its remainder underflows.
    CHECK_EQ(c[0], static_cast<std::uint16_t>((t + 1192) / 1193));
    CHECK_EQ(c[1], static_cast<std::uint16_t>((t + 9941) / 9942));
    CHECK_EQ(c[2], c[1]);
    CHECK_EQ(c[4], static_cast<std::uint16_t>((t + 11929) / 11930));
    CHECK_EQ(c[8], static_cast<std::uint16_t>(c[4] / 10)); // divider starts at 10
}

TEST("vpit slot callback at 50 Hz")
{
    VirtualPit pit;
    TimerCounters c{};
    pit.set_base_rate(0x0952);
    pit.set_counters(&c);
    int calls = 0, pending_sum = 0;
    pit.slot_set(0, [&](int pending, int) { ++calls, pending_sum += pending; }, 2);
    pit.advance(kPitHz); // 1 s
    CHECK(calls >= 49 && calls <= 51);
    CHECK_EQ(pending_sum, calls);
}

TEST("vpit bios ticks every 65536 PIT ticks")
{
    VirtualPit pit;
    pit.set_base_rate(0x0952);
    pit.advance(65536ull * 100 + 2386 * 3);
    // Each IRQ adds 2386 to a 16-bit accumulator; a carry chains to the BIOS clock.
    CHECK_EQ(pit.bios_ticks(), 100u);
    // Mirrored into the BIOS data area 0040:006C (the savegame seed reads it from there).
    std::uint8_t bda[4] = {0xAA, 0xAA, 0xAA, 0xAA};
    pit.set_bios_area(bda);
    CHECK_EQ(bda[0], 100);
    CHECK_EQ(bda[1] | bda[2] | bda[3], 0);
    pit.set_bios_ticks(0x12FFFF);
    pit.advance(65536ull);
    CHECK_EQ(bda[0] | bda[1], 0);
    CHECK_EQ(bda[2], 0x13);
}

TEST("vpit driver callback on the IRQ grid (29C8:0C15)")
{
    VirtualPit pit;
    pit.set_base_rate(0x0952);
    std::vector<std::uint64_t> at;
    int al_sum = 0;
    pit.drv_set_periodic([&](std::uint8_t al) { at.push_back(pit.elapsed()), al_sum += al; }, 5730);
    pit.advance(0x0952 * 3);
    CHECK(at.empty()); // no stack set (11BE): 10EE switches the callback off
    pit.drv_set_stack(true);
    pit.drv_set_periodic([&](std::uint8_t al) { at.push_back(pit.elapsed()), al_sum += al; }, 5730);
    CHECK_EQ(pit.irq_period(), 0x0952u);
    pit.advance(0x0952 * 3);
    // Remainder CS:00F0 starts at 1: call at IRQ 1, then 1 - 2386 + 5730 = 3345 → 959 → call at 3.
    CHECK_EQ(at.size(), 2u);
    CHECK_EQ(at[0], 0x0952u * 4);
    CHECK_EQ(at[1], 0x0952u * 6);
    CHECK_EQ(al_sum, 0);
    // Over a long run: one call per 5730 ticks on average.
    at.clear();
    pit.advance(5730ull * 1000);
    CHECK(at.size() >= 999 && at.size() <= 1001);
    // Base rate 0xFFFF while the driver runs: the IRQ period becomes the driver rate.
    CHECK_EQ(pit.set_base_rate(0xFFFF), 0x0952);
    CHECK_EQ(pit.irq_period(), 5730u);
    pit.drv_set_periodic({}, 0);
    CHECK_EQ(pit.irq_period(), 0xFFFFu);
}

TEST("vpit driver rate below the base rate reprograms the PIT")
{
    VirtualPit pit;
    pit.set_base_rate(0x0952);
    pit.drv_set_stack(true);
    int calls = 0;
    pit.drv_set_periodic([&](std::uint8_t) { ++calls; }, 0x200);
    CHECK_EQ(pit.irq_period(), 0x200u);
    pit.advance(0x200 * 10);
    CHECK_EQ(calls, 10);
    pit.drv_set_periodic([&](std::uint8_t) { ++calls; }, 0x1000); // higher: back to the base rate
    CHECK_EQ(pit.irq_period(), 0x0952u);
    pit.drv_set_periodic({}, 0);
    CHECK_EQ(pit.irq_period(), 0x0952u);
}

#include <thread>

#include "core/machine.h"

TEST("vpit timer_shutdown and a new timer_init (XP00 -> XP01, 29C8:18FB/1883)")
{
    VirtualPit pit;
    pit.init();
    TimerCounters c{};
    pit.set_base_rate(0x0952);
    pit.set_counters(&c);
    int slot_calls = 0, drv_calls = 0;
    pit.slot_set(0, [&](int, int) { ++slot_calls; }, 2);
    pit.drv_set_stack(true);
    pit.drv_set_periodic([&](std::uint8_t) { ++drv_calls; }, 0x1000);
    pit.advance(kPitHz / 10);
    CHECK(slot_calls > 0 && drv_calls > 0);
    const int s0 = slot_calls, d0 = drv_calls;
    const std::uint16_t c0 = c[4];
    pit.shutdown();
    CHECK_EQ(pit.irq_period(), 0x10000u);
    const std::uint32_t b0 = pit.bios_ticks();
    pit.advance(10ull * 0x10000);
    CHECK_EQ(slot_calls, s0); // chain off: no callbacks, no counters
    CHECK_EQ(drv_calls, d0);
    CHECK_EQ(c[4], c0);
    CHECK_EQ(pit.bios_ticks(), b0 + 10); // the BIOS INT 8 gets every IRQ
    pit.shutdown();                      // not installed: nothing
    const std::uint64_t t0 = pit.elapsed();
    pit.init(); // next program: start values of its image, hardware and BIOS clock stay
    CHECK_EQ(pit.elapsed(), t0);
    CHECK_EQ(pit.bios_ticks(), b0 + 10);
    CHECK_EQ(pit.irq_period(), 0x10000u);
    pit.advance(10ull * 0x10000);
    CHECK_EQ(slot_calls, s0); // no slots, no driver from the old program
    CHECK_EQ(drv_calls, d0);
    CHECK_EQ(pit.set_base_rate(0x0952), 0xFFFF); // base rate CS:0098 from the image
}

TEST("vga retrace at 70.086 Hz independent of the frame rate")
{
    for (unsigned rate : {60u, 144u}) {
        Machine m(rate);
        std::vector<std::uint64_t> starts;
        std::uint64_t frames = 0;
        std::thread logic([&] {
            try {
                for (int i = 0; i < 701; ++i) {
                    m.wait_vretrace();
                    starts.push_back(m.pit.elapsed());
                }
            } catch (const QuitRequest&) {
            }
            m.quit();
        });
        Frame f;
        while (m.wait_frame(f)) {
            ++frames;
            m.frame_tick();
        }
        logic.join();
        CHECK_EQ(starts.size(), 701u);
        CHECK_EQ(starts[0], 17025u); // ⌈1796 · 1193182 / 125875⌉
        for (std::size_t i = 1; i < starts.size(); ++i)
            CHECK(starts[i] - starts[i - 1] == 17024 || starts[i] - starts[i - 1] == 17025);
        // 700 retrace periods = 700 · 359200 / 25175000 s = 9.988 s
        CHECK_EQ(starts[700], (701ull * Machine::kRetraceNum + Machine::kRetraceDen - 1) / Machine::kRetraceDen);
        CHECK(frames + 1 >= starts[700] * rate / 1193182); // frames published on the way
    }
}

TEST("machine publishes frames at exact boundaries and quits cleanly")
{
    Machine m(60);
    std::uint64_t seen_elapsed = 0;
    bool quit_seen = false;
    std::thread logic([&] {
        try {
            for (;;) {
                m.vga()[0] = static_cast<std::uint8_t>(m.vga()[0] + 1);
                m.present();
                seen_elapsed = m.pit.elapsed();
            }
        } catch (const QuitRequest&) {
            quit_seen = true;
        }
    });
    struct Joiner { // on a failed CHECK the exception must not leave a joinable thread
        Machine& m;
        std::thread& t;
        ~Joiner()
        {
            if (t.joinable()) {
                m.quit();
                t.join();
            }
        }
    } joiner{m, logic};
    Frame f;
    std::uint64_t last = 0;
    for (int i = 0; i < 120; ++i) {
        CHECK(m.wait_frame(f));
        CHECK_EQ(f.number, last + 1);
        CHECK_EQ(f.vga[0], static_cast<std::uint8_t>(f.number));
        last = f.number;
        m.frame_tick();
    }
    m.quit();
    logic.join();
    CHECK(quit_seen);
    // 120 frames at 60 Hz = exactly 2 s of PIT ticks (boundaries n * 1193182 / 60).
    CHECK(seen_elapsed >= 119ull * kPitHz / 60 && seen_elapsed <= 120ull * kPitHz / 60);
}

#include "core/heap.h"

TEST("heap 307D: start-up layout as observed in DOSBox-X (docs/modules/heap.md)")
{
    DosMemory mem;
    const std::uint16_t cs = ghidra_seg(0x307D), dg = ghidra_seg(0x350A);
    // initial code-segment variables of the module (from the program image)
    mem.set16(cs, 0x0, 0x85);
    mem.set16(cs, 0x4, 0x92);
    mem.set16(cs, 0x8, 0xBE);
    mem.set16(cs, 0xC, 0x100);
    // Turbo C start-up: program block up to 3232h, arena head DS:007D = DS:0081 = 3232h
    Heap h(mem);
    h.dos().reset(0x2A1E);
    mem.set16(dg, 0x6F, kPspSeg);
    mem.set16(dg, 0x7D, 0x3232);
    mem.set16(dg, 0x81, 0x3232);
    const FarPtr env = h.alloc(0x20); // _setenvp
    CHECK_EQ(env.seg, 0x3233);
    CHECK_EQ(env.off, 0);
    CHECK_EQ(mem.u16(dg, 0x81), 0x3333);
    CHECK_EQ(mem.u16(0x3232, 0x8), 0x101);   // arena size
    CHECK_EQ(mem.u8(0x3232, 0xA), 0x54);     // first arena block, used
    CHECK_EQ(mem.u16(0x3232, 0xE), 3);
    CHECK_EQ(mem.u8(0x3235, 0xA), 0xAA);     // rest free, class 7
    CHECK_EQ(mem.u16(0x3235, 0xE), 0xFD);
    CHECK_EQ(mem.u16(cs, 0x1E), 0x3235);
    CHECK_EQ(mem.u16(0x3236, 0x6), 0xFF02);
    CHECK_EQ(mem.u16(0x0813, 3), 0x2B1F);    // program block grown by 100h
    h.init(); // already set up
    std::uint16_t seg = 0, blocks = 0x40;    // 2FB8:0270
    CHECK_EQ(h.dos().alloc(seg, blocks), 0);
    CHECK_EQ(seg, 0x3334);
    const FarPtr back = h.alloc_huge_fill(0xFFDC);
    CHECK_EQ(back.seg, 0x3376);              // new region, MCB 3374h
    CHECK_EQ(mem.u16(cs, 0xE), 0x3375);
    CHECK_EQ(mem.u16(0x3375, 0xE), 0xFFF);
    CHECK_EQ(h.free(back), 0);               // whole region back to DOS
    CHECK_EQ(mem.u16(0x3374, 1), 0);
    CHECK_EQ(h.free(back), 3);               // header unchanged, region list check fails
}

TEST("vga default DAC after mode 13h")
{
    const auto d = bifi::core::vga_default_dac();
    auto rgb = [&](int i) { return (d[3 * i] << 16) | (d[3 * i + 1] << 8) | d[3 * i + 2]; };
    // entries the game never sets, observed in the original (framelog15, snap20000.bin)
    CHECK(rgb(64) == 0x3F1F1F);
    CHECK(rgb(65) == 0x3F271F);
    CHECK(rgb(72) == 0x1F3F1F);
    CHECK(rgb(7) == 0x2A2A2A);
    CHECK(rgb(31) == 0x3F3F3F);
    CHECK(rgb(32) == 0x00003F);
    CHECK(rgb(247) == 0x0B0C10);
    CHECK(rgb(248) == 0 && rgb(255) == 0);
}
