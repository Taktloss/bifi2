// Bi-Fi 2 source port – virtual PIT: the timer core of the original (XP01 29C8, PSM 2.00)
// driven by virtual time instead of hardware interrupts. Doc: docs/modules/timer.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <functional>

namespace bifi::core {

constexpr std::uint32_t kPitHz = 1193182;

// Counter block (orig: DS:1CE8, 12 words): [0] ms, [1..3] 1/120 s, [4..7] 1/100 s,
// [8..11] 1/10 s. The game reads and also writes these words.
using TimerCounters = std::array<std::uint16_t, 12>;

class VirtualPit {
public:
    // Slot callback (orig: far call from the IRQ, 29C8:0D50): `pending` = number of elapsed
    // periods since the last call, `steps` = 1/100-s steps of the current IRQ.
    using SlotFn = std::function<void(int pending, int steps)>;

    // orig: XP01 29C8:166D timer_set_base_rate (values < 0x64 are ignored). Only the plain
    // case is ported: no sound-driver rate is active, so the IRQ period becomes `divisor`.
    void set_base_rate(std::uint16_t divisor);
    // orig: XP01 29C8:170F timer_set_counters – also resets the 1/10-s divider to 10.
    void set_counters(TimerCounters* block);
    // The same with the block in the emulated DOS memory (24 bytes, little-endian words).
    void set_counters_bytes(std::uint8_t* block);
    // orig: XP01 29C8:1402 timer_slot_set(slot, callback, rate) – rate in 1/100 s, 0/none clears.
    void slot_set(unsigned slot, SlotFn fn, std::uint16_t rate);

    // Let `ticks` PIT ticks of virtual time pass; due IRQs are processed in order.
    void advance(std::uint64_t ticks);
    // Ticks until the next IRQ.
    std::uint32_t ticks_to_irq() const { return to_irq_; }

    std::uint64_t elapsed() const { return elapsed_; }
    std::uint32_t irq_period() const { return period_; }
    // BIOS tick counter 0040:006C (incremented each 65536 PIT ticks via the chained old INT 8).
    std::uint32_t bios_ticks() const { return bios_ticks_; }
    void set_bios_ticks(std::uint32_t t) { bios_ticks_ = t; }

private:
    struct Slot {
        SlotFn fn;
        std::uint16_t rest = 0;    // +4
        std::uint16_t pending = 0; // +6
        std::uint16_t rate = 0;    // +8
    };

    void irq();

    std::uint32_t period_ = 0x10000; // CS:0096 (PIT reload 0 = 65536 until set_base_rate)
    std::uint32_t to_irq_ = 0x10000;
    std::uint64_t elapsed_ = 0;
    std::uint8_t* counters_ = nullptr;  // CS:00DE (12 little-endian words)
    void count(unsigned i, unsigned n = 1);
    std::uint16_t rest_ms_ = 0;         // CS:00E6
    std::uint16_t rest_120_ = 0;        // CS:00E8
    std::uint16_t rest_100_ = 0;        // CS:00EA
    std::int8_t tenth_div_ = 10;        // CS:00EC
    std::uint16_t bios_acc_ = 0;        // CS:00E4
    std::uint32_t bios_ticks_ = 0;
    std::uint16_t slot_rest_ = 0;       // CS:0110
    std::array<Slot, 8> slots_{};       // CS:0116, 10 bytes each
};

} // namespace bifi::core
