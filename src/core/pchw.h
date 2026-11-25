// Bi-Fi 2 source port – emulated PC hardware for the ported sound drivers: interrupt
// controller (8259 pair), DMA controller (8237, channels 0–3), PIT channel 2 with port 61h and
// a Sound Blaster 16 (DSP + mixer). Not original code; the behaviour follows the chips' data
// sheets and DOSBox where the original was observed. Doc: docs/modules/pchw.md.
// The same model exists in Python for the differential tests (tests/re/pchw.py).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <functional>

#include "core/dosmem.h"

namespace bifi::core {

class Pic {
public:
    // Called when an interrupt is delivered (vector 08h–0Fh, 70h–77h). The handler runs
    // synchronously; it ends the interrupt with an EOI (out 20h/A0h, 20h).
    std::function<void(std::uint8_t vector)> on_irq;

    void raise(unsigned irq);           // edge: request line irq (0–15)
    std::uint8_t in(std::uint16_t port);
    void out(std::uint16_t port, std::uint8_t v);
    // CPU interrupt flag (cli/sti of the ported code); sti delivers pending requests.
    void set_if(bool on);
    bool if_flag() const { return if_; }

    std::array<std::uint8_t, 2> imr{0xF8, 0x0C}; // measured in DOSBox-X (docs/modules/pchw.md)
    std::array<std::uint8_t, 2> irr{}, isr{};

private:
    void deliver();
    bool if_ = true;
    bool delivering_ = false;
};

class Dma8237 {
public:
    struct Channel {
        std::uint16_t base_addr = 0, base_count = 0, addr = 0, count = 0;
        std::uint8_t mode = 0, page = 0;
        bool masked = true;
    };
    std::array<Channel, 4> ch{};
    std::uint8_t status = 0; // bits 0–3 terminal count (cleared on read)
    bool flipflop = false;

    std::uint8_t in(std::uint16_t port);
    void out(std::uint16_t port, std::uint8_t v);
    // Device side: transfers up to n bytes of channel c (memory → device) into `dst`; returns
    // the number transferred (fewer when the channel is masked or reaches TC without auto-init).
    unsigned read(const DosMemory& mem, unsigned c, std::uint8_t* dst, unsigned n);
};

// PIT channel 2 and port 61h (speaker gate) – used by the drivers as a short delay.
// Model: every read of port 42h is one PIT tick later (the counter steps by 1 while the gate
// is on), so wait loops end deterministically.
class Pit2 {
public:
    std::uint8_t in(std::uint16_t port);
    void out(std::uint16_t port, std::uint8_t v);

private:
    std::uint8_t ctrl_ = 0xB6, port61_ = 0;
    std::uint16_t reload_ = 0, count_ = 0, latch_ = 0;
    bool latched_ = false, hi_next_ = false, whi_next_ = false;
};

class Sb16 {
public:
    std::uint16_t base = 0x220;
    unsigned irq = 7, dma = 1;
    // Output of a played block: start time (PIT ticks), bytes as fetched by DMA, channels,
    // sample frames per second.
    std::function<void(std::uint64_t tick, const std::uint8_t* data, unsigned n, unsigned channels, unsigned rate)> on_output;

    Sb16(Pic& pic, Dma8237& dma8237, const DosMemory& mem);
    bool owns(std::uint16_t port) const { return port >= base && port < base + 0x10; }
    std::uint8_t in(std::uint16_t port);
    void out(std::uint16_t port, std::uint8_t v);

    // Virtual time: `now` is the time of the I/O accesses; run_until processes the block ends
    // (DMA fetch of the next block, IRQ) up to `tick`.
    void set_now(std::uint64_t tick) { now_ = tick; }
    std::uint64_t now() const { return now_; }
    std::uint64_t next_event() const; // UINT64_MAX when idle
    void run_until(std::uint64_t tick);

    std::array<std::uint8_t, 256> mixer{};

private:
    void reset();
    void command(std::uint8_t v);
    void start_block();
    void put(std::uint8_t v) { out_.push_back(v); }

    Pic& pic_;
    Dma8237& dma_;
    const DosMemory& mem_;
    std::uint64_t now_ = 0;
    // DSP
    bool in_reset_ = false;
    std::deque<std::uint8_t> out_;
    std::uint8_t last_ = 0xAA;
    unsigned write_busy_ = 0;
    std::uint8_t cmd_ = 0;
    unsigned need_ = 0, got_ = 0;
    std::array<std::uint8_t, 3> par_{};
    std::uint8_t mixer_index_ = 0;
    bool irq8_pending_ = false;
    bool speaker_ = false;
    unsigned rate_ = 22050;      // frames/s (41h) or from the time constant (40h)
    unsigned block_ = 0x800;     // bytes per block (48h, 14h, Cxh length + 1)
    // playback
    enum class Mode { Off, Single, Auto } mode_ = Mode::Off;
    bool paused_ = false, exit_auto_ = false;
    unsigned channels_ = 1, cur_block_ = 0, cur_rate_ = 22050;
    std::uint64_t block_start_ = 0, block_end_ = 0;
};

// The devices together, addressed by port.
class PcHw {
public:
    explicit PcHw(const DosMemory& mem) : sb(pic, dma, mem) {}
    Pic pic;
    Dma8237 dma;
    Pit2 pit2;
    Sb16 sb;

    std::uint8_t in(std::uint16_t port);
    void out(std::uint16_t port, std::uint8_t v);
};

} // namespace bifi::core
