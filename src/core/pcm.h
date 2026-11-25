// Bi-Fi 2 source port – digital output of the emulated sound card mixed into the FM stream.
// Not original code (replaces the DAC of the card). Doc: docs/modules/pchw.md ("Tonausgabe").
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace bifi::core {

// Blocks as the card fetched them by DMA (start time in PIT ticks, 8-bit unsigned samples,
// mono or stereo interleaved left/right) are resampled to the output rate (linear) and added
// to the stereo int16 stream of OplOut. Pure function of the blocks (reproducible in tests).
class PcmOut {
public:
    // gain_l/gain_r: linear factor of the card's mixer (voice volume).
    void block(std::uint64_t tick, const std::uint8_t* data, unsigned n, unsigned channels, unsigned rate,
               float gain_l, float gain_r);
    // Adds to `buf` (interleaved stereo); its first pair is output sample number `first` of
    // a stream with `out_rate` samples per second (sample n at PIT tick n · kPitHz / out_rate).
    void mix(std::uint64_t first, unsigned out_rate, std::span<std::int16_t> buf);
    void reset() { blocks_.clear(); }

private:
    struct Block {
        std::uint64_t tick;
        std::vector<std::uint8_t> data;
        unsigned channels, rate, frames;
        float gain[2];
    };
    float sample(std::size_t bi, std::size_t frame, unsigned ch) const;
    std::deque<Block> blocks_;
};

} // namespace bifi::core
