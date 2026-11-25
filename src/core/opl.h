// Bi-Fi 2 source port – FM output: Nuked OPL3 driven by the virtual PIT time.
// Not original code (replaces the OPL chip). Doc: docs/modules/sound.md ("Ausgabe").
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace bifi::core {

// The chip runs at its native rate (14.31818 MHz / 288 = 49716 Hz); sample n lies at PIT tick
// n · 1193182 / 49716. A register write at tick t takes effect from the first sample at or
// after t. Rendering is a pure function of the timed writes (reproducible in tests).
class OplOut {
public:
    static constexpr unsigned kRate = 49716;

    OplOut();
    ~OplOut();
    OplOut(const OplOut&) = delete;
    OplOut& operator=(const OplOut&) = delete;

    // Register write through port `port` (index port 388h/38Ah style: bit 1 = second bank).
    void write(std::uint64_t tick, std::uint16_t port, std::uint8_t reg, std::uint8_t val);
    // Appends the stereo samples (interleaved int16) up to tick `tick` to `out`.
    void render_until(std::uint64_t tick, std::vector<std::int16_t>& out);
    void reset();
    // Samples generated so far (after render_until: all of them handed out).
    std::uint64_t samples() const { return samples_; }

private:
    struct Chip;
    std::unique_ptr<Chip> chip_;
    std::uint64_t samples_ = 0;      // samples generated so far
    std::vector<std::int16_t> held_; // samples rendered by write() not yet handed out
};

} // namespace bifi::core
