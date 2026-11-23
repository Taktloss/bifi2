// Bi-Fi 2 source port – virtual PIT (timer core of XP01 29C8).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vtime.h"

#include <bit>

namespace bifi::core {

namespace {

constexpr std::uint16_t kStepMs = 0x04A9;   // 1193 ticks
constexpr std::uint16_t kStep120 = 0x26D6;  // 9942 ticks
constexpr std::uint16_t kStep100 = 0x2E9A;  // 11930 ticks
constexpr std::uint32_t kMidnight = 0x1800B0; // BIOS ticks per day

// "sub rest, ax; jae done; loop: count++; add rest, step; jae loop" – 16-bit remainder
// counter; returns how many steps elapsed.
unsigned count_steps(std::uint16_t& rest, std::uint16_t ax, std::uint16_t step)
{
    unsigned n = 0;
    std::uint32_t r = rest;
    if (r >= ax) {
        rest = static_cast<std::uint16_t>(r - ax);
        return 0;
    }
    r = (r - ax) & 0xFFFF;
    do {
        ++n;
        r += step;
    } while (r <= 0xFFFF);
    rest = static_cast<std::uint16_t>(r);
    return n;
}

} // namespace

// orig: XP01 29C8:166D timer_set_base_rate
void VirtualPit::set_base_rate(std::uint16_t divisor)
{
    if (divisor < 0x64)
        return;
    period_ = divisor;
    // UNVERIFIED: the PIT is reprogrammed immediately; the current countdown restarts.
    to_irq_ = period_;
}

// orig: XP01 29C8:170F timer_set_counters
void VirtualPit::set_counters(TimerCounters* block)
{
    static_assert(std::endian::native == std::endian::little, "TimerCounters words must be little-endian");
    set_counters_bytes(block ? reinterpret_cast<std::uint8_t*>(block->data()) : nullptr);
}

void VirtualPit::set_counters_bytes(std::uint8_t* block)
{
    counters_ = block;
    if (block)
        tenth_div_ = 10;
}

void VirtualPit::count(unsigned i, unsigned n)
{
    std::uint8_t* p = counters_ + 2 * i;
    const auto v = static_cast<std::uint16_t>(p[0] | p[1] << 8);
    const auto r = static_cast<std::uint16_t>(v + n);
    p[0] = static_cast<std::uint8_t>(r);
    p[1] = static_cast<std::uint8_t>(r >> 8);
}

// orig: XP01 29C8:1402 timer_slot_set, 29C8:12D0 timer_slot_set_internal
void VirtualPit::slot_set(unsigned slot, SlotFn fn, std::uint16_t rate)
{
    if (slot >= slots_.size())
        return;
    Slot& s = slots_[slot];
    if (!fn) {
        s = Slot{};
        return;
    }
    s.fn = std::move(fn);
    s.rate = rate;
    s.rest = rate;
    s.pending = 0;
}

void VirtualPit::advance(std::uint64_t ticks)
{
    while (ticks >= to_irq_) {
        ticks -= to_irq_;
        elapsed_ += to_irq_;
        to_irq_ = period_;
        irq();
    }
    to_irq_ -= static_cast<std::uint32_t>(ticks);
    elapsed_ += ticks;
}

void VirtualPit::irq()
{
    const auto ax = static_cast<std::uint16_t>(period_); // CS:0096
    // orig: XP01 29C8:0A3F timer_isr_counters (and the stack variant 0AF9)
    if (counters_) {
        count(0, count_steps(rest_ms_, ax, kStepMs));
        for (unsigned n = count_steps(rest_120_, ax, kStep120); n; --n)
            for (unsigned i = 1; i <= 3; ++i)
                count(i);
        // 1/100 s with the 1/10-s divider inside the loop (0A8F…0AD7).
        std::uint32_t r = rest_100_;
        if (r >= ax) {
            rest_100_ = static_cast<std::uint16_t>(r - ax);
        } else {
            r = (r - ax) & 0xFFFF;
            do {
                for (unsigned i = 4; i <= 7; ++i)
                    count(i);
                if (--tenth_div_ <= 0) {
                    for (unsigned i = 8; i <= 11; ++i)
                        count(i);
                    tenth_div_ = static_cast<std::int8_t>(tenth_div_ + 10);
                }
                r += kStep100;
            } while (r <= 0xFFFF);
            rest_100_ = static_cast<std::uint16_t>(r);
        }
    }
    // BIOS clock: chained old INT 8 every 65536 ticks (0AB6/0ABD).
    std::uint32_t acc = static_cast<std::uint32_t>(bios_acc_) + ax;
    bios_acc_ = static_cast<std::uint16_t>(acc);
    if (acc > 0xFFFF && ++bios_ticks_ >= kMidnight)
        bios_ticks_ = 0; // UNVERIFIED: midnight flag 0040:0070 not modelled

    // orig: XP01 29C8:0CE3 slot dispatch: 1/100-s steps of this IRQ, then each active slot.
    // (The nested path 0C9D only matters while a callback is still running – not modelled.)
    const unsigned steps = count_steps(slot_rest_, ax, kStep100);
    for (auto& s : slots_) {
        if (!s.rate)
            continue;
        std::uint32_t pend = s.pending;
        std::uint32_t r = s.rest;
        if (r >= steps) {
            s.rest = static_cast<std::uint16_t>(r - steps);
            if (!pend)
                continue;
        } else {
            r = (r - steps) & 0xFFFF;
            do {
                ++pend;
                r += s.rate;
            } while (r <= 0xFFFF);
            s.rest = static_cast<std::uint16_t>(r);
        }
        s.pending = 0;
        if (s.fn)
            s.fn(static_cast<int>(pend), static_cast<int>(steps));
    }
}

} // namespace bifi::core
