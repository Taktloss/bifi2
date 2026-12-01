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

    // Periodic driver callback (orig: lcall [CS:00FA] from the IRQ, 29C8:0C46); AL = catch-up
    // counter CS:00ED (counts down to 0 over the calls of one IRQ).
    using DrvFn = std::function<void(std::uint8_t al)>;

    // orig: XP01 29C8:166D timer_set_base_rate – values < 0x64 are ignored; returns the
    // previous base rate CS:0098. The IRQ period is the minimum with an active driver rate.
    std::uint16_t set_base_rate(std::uint16_t divisor);
    // orig: XP01 29C8:11BE tdrv_set_stack(ES:BX) – only "stack set" (ES:BX ≠ 0) matters here.
    void drv_set_stack(bool set) { drv_stack_ = set; }
    // orig: XP01 29C8:10EE tdrv_set_periodic_stack(ES:BX, AX) – callback every `ticks` PIT
    // ticks; no stack or ticks = 0 switches it off (the callback pointer is then kept).
    void drv_set_periodic(DrvFn fn, std::uint16_t ticks);
    // orig: XP01 29C8:170F timer_set_counters – also resets the 1/10-s divider to 10.
    void set_counters(TimerCounters* block);
    // The same with the block in the emulated DOS memory (24 bytes, little-endian words).
    void set_counters_bytes(std::uint8_t* block);
    // orig: XP01 29C8:1402 timer_slot_set(slot, callback, rate) – rate in 1/100 s, 0/none clears.
    void slot_set(unsigned slot, SlotFn fn, std::uint16_t rate);
    // orig: XP01 29C8:1883 / XP00 1B07:1883 timer_init – INT 8 hooked. The timer core keeps its
    // state in the program's code segment, so a newly started program begins with the values
    // of its image: everything except the hardware (PIT period, virtual time) and the BIOS
    // clock returns to the start values; no counter block. Already installed: nothing.
    void init();
    // orig: XP01 29C8:18FB / XP00 1B07:18FB timer_shutdown – PIT channel 0 back to 65536, flags
    // CS:0088 = 0 (driver callback and slots off), CS:009A = FFFFh, old INT 8 restored (no
    // counters any more; the BIOS clock gets every IRQ). Not installed: nothing. PIT 2/speaker:
    // not modelled.
    void shutdown();

    // Let `ticks` PIT ticks of virtual time pass; due IRQs are processed in order.
    void advance(std::uint64_t ticks);
    // Ticks until the next IRQ.
    std::uint32_t ticks_to_irq() const { return to_irq_; }

    std::uint64_t elapsed() const { return elapsed_; }
    std::uint32_t irq_period() const { return period_; }
    // BIOS tick counter 0040:006C (incremented each 65536 PIT ticks via the chained old INT 8).
    std::uint32_t bios_ticks() const { return bios_ticks_; }
    void set_bios_ticks(std::uint32_t t);
    // Where the BIOS keeps the counter (0040:006C, 4 bytes little-endian in the emulated DOS
    // memory): every change is written there as the BIOS INT 8 does; the game reads it from
    // memory (savegame seed 1EE6:023F, CFG 1EE6:0371). nullptr = not mirrored (tests).
    void set_bios_area(std::uint8_t* p);

private:
    struct Slot {
        SlotFn fn;
        std::uint16_t rest = 0;    // +4
        std::uint16_t pending = 0; // +6
        std::uint16_t rate = 0;    // +8
    };

    void irq();
    void drv_irq(std::uint16_t ax);
    void reprogram(std::uint16_t divisor);

    std::uint32_t period_ = 0x10000; // CS:0096 (PIT reload 0 = 65536 until set_base_rate)
    std::uint16_t base_ = 0xFFFF;    // CS:0098 base rate
    std::uint16_t target_ = 0xFFFF;  // CS:009A wanted IRQ period (minimum of the users)
    // Driver callback (0C15): CS:00EE rate, CS:00F0 remainder, CS:00F2/F4 stack, CS:00FA
    // callback, CS:0089 bit 0 active. The catch-up counter CS:00ED is not kept: without
    // nested IRQs it is FFh between the calls (drv_irq).
    DrvFn drv_fn_;
    std::uint16_t drv_ticks_ = 0xFFFF;
    std::uint16_t drv_rest_ = 1;
    bool drv_stack_ = false;
    bool drv_active_ = false;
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
    std::uint8_t* bios_area_ = nullptr;
    void bios_tick();
    std::uint16_t slot_rest_ = 0;       // CS:0110
    std::array<Slot, 8> slots_{};       // CS:0116, 10 bytes each
    bool unhooked_ = false;             // after timer_shutdown: INT 8 = BIOS again
    bool installed_ = false;            // CS:0086 (0/1): timer_init done
};

} // namespace bifi::core
