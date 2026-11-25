// Bi-Fi 2 source port – digital output of the emulated sound card (see pcm.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/pcm.h"

#include <algorithm>
#include <cmath>

#include "core/vtime.h"

namespace bifi::core {

void PcmOut::block(std::uint64_t tick, const std::uint8_t* data, unsigned n, unsigned channels, unsigned rate,
                   float gain_l, float gain_r)
{
    if (n == 0 || channels == 0 || rate == 0)
        return;
    Block b{tick, std::vector<std::uint8_t>(data, data + n), channels, rate, n / channels, {gain_l, gain_r}};
    // A block replaces what is left of an earlier one from its start (a new output start).
    while (!blocks_.empty() && blocks_.back().tick >= tick)
        blocks_.pop_back();
    blocks_.push_back(std::move(b));
}

// Value of `frame` in block `bi` (continuing into the following block when it starts right
// there), centred around 0, −128…127.
float PcmOut::sample(std::size_t bi, std::size_t frame, unsigned ch) const
{
    while (bi < blocks_.size()) {
        const Block& b = blocks_[bi];
        if (frame < b.frames) {
            const unsigned c = b.channels == 2 ? ch : 0;
            return (static_cast<float>(b.data[frame * b.channels + c]) - 128.0f) * b.gain[ch];
        }
        if (bi + 1 >= blocks_.size())
            break;
        const Block& nb = blocks_[bi + 1];
        const std::uint64_t end = b.tick + (static_cast<std::uint64_t>(b.frames) * kPitHz + b.rate - 1) / b.rate;
        if (nb.tick > end + 2) // gap: the output stopped in between
            break;
        frame -= b.frames;
        ++bi;
    }
    return 0.0f;
}

void PcmOut::mix(std::uint64_t first, unsigned out_rate, std::span<std::int16_t> buf)
{
    const std::size_t pairs = buf.size() / 2;
    std::size_t bi = 0;
    for (std::size_t k = 0; k < pairs; ++k) {
        const double t = static_cast<double>(first + k) * kPitHz / out_rate; // PIT ticks
        while (bi + 1 < blocks_.size() && static_cast<double>(blocks_[bi + 1].tick) <= t)
            ++bi;
        if (blocks_.empty() || static_cast<double>(blocks_[bi].tick) > t)
            continue;
        const Block& b = blocks_[bi];
        const double pos = (t - static_cast<double>(b.tick)) * b.rate / kPitHz;
        const auto f = static_cast<std::size_t>(pos);
        if (f >= b.frames)
            continue; // after the last block: the card stopped
        const auto frac = static_cast<float>(pos - static_cast<double>(f));
        // The next frame may lie in a block the card has not fetched yet (it is fetched at the
        // end of this one, after this render): then the last frame is held.
        const bool next = f + 1 < b.frames || bi + 1 < blocks_.size();
        for (unsigned ch = 0; ch < 2; ++ch) {
            const float a = sample(bi, f, ch), c = next ? sample(bi, f + 1, ch) : a;
            const float v = (a + (c - a) * frac) * 256.0f + static_cast<float>(buf[2 * k + ch]);
            buf[2 * k + ch] = static_cast<std::int16_t>(std::clamp(v, -32768.0f, 32767.0f));
        }
    }
    // Blocks that ended before the last mixed sample are not needed any more (keep one).
    const double t_end = static_cast<double>(first + pairs) * kPitHz / out_rate;
    while (blocks_.size() > 1) {
        const Block& b = blocks_.front();
        const double end = static_cast<double>(b.tick) + static_cast<double>(b.frames) * kPitHz / b.rate;
        if (end + 1.0 >= t_end || static_cast<double>(blocks_[1].tick) > t_end)
            break;
        blocks_.pop_front();
    }
}

} // namespace bifi::core
