// Bi-Fi 2 source port – tests for the core (virtual PIT).
// Expected values: docs/modules/timer.md (rules of XP01 29C8:0A3F, measurements in DOSBox-X).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vtime.h"
#include "test.h"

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
}
