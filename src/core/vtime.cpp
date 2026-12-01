// Bi-Fi 2 source port – virtual PIT (timer core of XP01 29C8).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vtime.h"

#include <bit>
#include <stdexcept>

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

// PIT channel 0, mode 2 (out 43h, 34h; out 40h, lo; out 40h, hi) and CS:0094 = CS:0096 = divisor.
// Writing the control word resets the 8254 counter, so the countdown restarts now.
void VirtualPit::reprogram(std::uint16_t divisor)
{
    period_ = divisor;
    to_irq_ = period_;
}

// orig: XP01 29C8:166D timer_set_base_rate. Port: the flags CS:0088 & 43h (other timer users
// that delay the reprogramming) and the rates CS:00D4/CS:0192 (29C8:1059, 15CC) are never
// active – the game loads no driver that uses them.
std::uint16_t VirtualPit::set_base_rate(std::uint16_t bx)
{
    const std::uint16_t old = base_;
    if (bx < 0x64)
        return old;
    base_ = bx;
    if (bx == target_)
        return old;
    if (bx > target_) {
        if (old != target_) // a lower rate of another user stays in force
            return old;
        std::uint16_t ax = bx;
        if (drv_active_ && ax >= drv_ticks_)
            ax = drv_ticks_;
        if (ax == target_)
            return old;
        if (ax < bx)
            bx = ax;
    }
    target_ = bx;
    reprogram(bx);
    return old;
}

// orig: XP01 29C8:10EE tdrv_set_periodic_stack (same simplifications as set_base_rate).
void VirtualPit::drv_set_periodic(DrvFn fn, std::uint16_t ax)
{
    if (!drv_stack_ || ax == 0) {
        drv_active_ = false; // 115D: ticks CS:00EE and callback stay as they were
        ax = base_;
    } else {
        drv_ticks_ = ax;
        drv_fn_ = std::move(fn);
        drv_active_ = true;
        if (ax == target_)
            return;
        if (ax < target_) {
            target_ = ax;
            reprogram(ax);
            return;
        }
        if (ax > base_) // 114C: a higher rate gives the IRQ period back to the base rate
            ax = base_;
    }
    target_ = ax; // 1167
    if (ax != period_)
        reprogram(ax);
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

void VirtualPit::init()
{
    if (installed_)
        return;
    const std::uint32_t period = period_, to_irq = to_irq_, bios = bios_ticks_;
    const std::uint64_t elapsed = elapsed_;
    std::uint8_t* const area = bios_area_;
    *this = VirtualPit{};
    period_ = period;
    to_irq_ = to_irq;
    bios_ticks_ = bios;
    bios_area_ = area;
    elapsed_ = elapsed;
    installed_ = true;
}

void VirtualPit::shutdown()
{
    if (!installed_)
        return;
    installed_ = false;
    reprogram(0); // out 43h, 34h; out 40h, 0; out 40h, 0
    period_ = 0x10000;
    to_irq_ = period_;
    drv_active_ = false;
    for (auto& s : slots_)
        s = Slot{}; // not called any more (CS:0088 = 0); the next program starts with its image
    drv_fn_ = {};
    target_ = 0xFFFF;
    counters_ = nullptr;
    unhooked_ = true;
}

// BIOS INT 8: 0040:006C + 1, at midnight (1800B0h) back to 0.
void VirtualPit::bios_tick()
{
    if (++bios_ticks_ >= kMidnight)
        bios_ticks_ = 0; // UNVERIFIED: midnight flag 0040:0070 not modelled
    if (bios_area_)
        for (unsigned i = 0; i < 4; ++i)
            bios_area_[i] = static_cast<std::uint8_t>(bios_ticks_ >> (8 * i));
}

void VirtualPit::set_bios_ticks(std::uint32_t t)
{
    bios_ticks_ = t;
    if (bios_area_)
        for (unsigned i = 0; i < 4; ++i)
            bios_area_[i] = static_cast<std::uint8_t>(bios_ticks_ >> (8 * i));
}

void VirtualPit::set_bios_area(std::uint8_t* p)
{
    bios_area_ = p;
    set_bios_ticks(bios_ticks_);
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
    if (unhooked_) { // BIOS INT 8 directly (period 65536 after timer_shutdown)
        bios_tick();
        return;
    }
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
    if (acc > 0xFFFF)
        bios_tick();

    if (drv_active_)
        drv_irq(ax);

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

// orig: XP01 29C8:0C15 – driver callback in the IRQ chain (after counters and BIOS clock,
// before the slots). Remainder CS:00F0 -= period; per underflow one call, CS:00ED counts the
// due calls and is passed in AL (n−1 … 0). Port: callbacks never overlap an IRQ, so the
// nested-IRQ paths (0C5D/0C8A, CS:00ED ≠ FFh on entry) do not occur; the IRQ period never
// exceeds the driver rate (target ≤ CS:00EE while active), so there is at most one call.
void VirtualPit::drv_irq(std::uint16_t ax)
{
    std::uint32_t r = drv_rest_;
    if (r >= ax) {
        drv_rest_ = static_cast<std::uint16_t>(r - ax);
        return;
    }
    r = (r - ax) & 0xFFFF;
    unsigned n = 0;
    do {
        ++n;
        r += drv_ticks_;
    } while (r <= 0xFFFF);
    drv_rest_ = static_cast<std::uint16_t>(r);
    if (n > 0x80) // 0C6E: CS:00ED overflows, the IRQ ends without a call (unreachable, see above)
        throw std::logic_error("VirtualPit: driver catch-up counter overflow");
    for (unsigned al = n; al-- > 0;) {
        const DrvFn fn = drv_fn_; // lcall [CS:00FA] – the callback may change it
        if (fn)
            fn(static_cast<std::uint8_t>(al));
    }
}

} // namespace bifi::core
