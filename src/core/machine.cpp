// Bi-Fi 2 source port – virtual machine (VGA, DAC, time, input) between logic and platform.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/machine.h"

#include <algorithm>
#include <cmath>

namespace bifi::core {

void Machine::enable_hw()
{
    hw_on_ = true;
    // SB16 mixer: master (30h/31h) × voice (32h/33h) as the gain of the digital output,
    // master × FM (34h/35h) for the OPL output (mixer_gain); like DOSBox-X CTMIXER_UpdateVolumes.
    // UNVERIFIED: full scale of the 8-bit DAC = full scale of the FM output; tone control
    // (44h–47h) is not applied.
    hw.sb.on_output = [this](std::uint64_t tick, const std::uint8_t* data, unsigned n, unsigned ch, unsigned rate) {
        if (!audio_on_)
            return;
        pcm_.block(tick, data, n, ch, rate, mixer_gain(0x30) * mixer_gain(0x32),
                   mixer_gain(0x31) * mixer_gain(0x33));
    };
}

// Gain of a 5-bit SB16 mixer volume (register value >> 3): 2 dB per step below 1Fh.
// UNVERIFIED: DOSBox-X calc_vol takes 1 dB less below step 0Ah (31 − 20); not reproduced.
float Machine::mixer_gain(std::uint8_t reg) const
{
    return std::pow(10.0f, static_cast<float>((static_cast<int>(hw.sb.mixer[reg] >> 3) - 31) * 2) / 20.0f);
}

// Interrupts of the card that are due: the main program runs with IF set.
void Machine::hw_events()
{
    const std::uint64_t now = pit.elapsed();
    if (hw.sb.next_event() <= now) {
        hw.pic.set_if(true);
        hw.sb.run_until(now);
    }
}

void Machine::advance(std::uint64_t pit_ticks)
{
    for (;;) {
        if (hw_on_)
            hw_events();
        // Frame boundaries lie exactly at n * kPitHz / frame_rate (no drift).
        const std::uint64_t boundary = (frame_number_ + 1) * kPitHz / frame_rate_;
        const std::uint64_t now = pit.elapsed();
        if (now < boundary) {
            if (pit_ticks == 0)
                break;
            std::uint64_t step = std::min(pit_ticks, boundary - now);
            if (hw_on_) { // stop at the next block end of the card (its IRQ at the exact time)
                const std::uint64_t ev = hw.sb.next_event();
                if (ev > now)
                    step = std::min(step, ev - now);
            }
            // A driver callback inside may itself let time pass (busy wait for the card's
            // IRQ in a timer callback): then the time can lie beyond the boundary afterwards.
            pit.advance(step);
            pit_ticks -= step;
            continue;
        }
        // Frame boundary: publish and wait until the platform grants the next period.
        if (audio_on_) {
            const std::size_t from = audio_render_.size();
            opl.render_until(boundary, audio_render_);
            const std::size_t pairs = (audio_render_.size() - from) / 2;
            if (hw_on_) { // FM volume of the SB16 mixer (all F8h = 1.0 unless a driver set it)
                const float g[2] = {mixer_gain(0x30) * mixer_gain(0x34), mixer_gain(0x31) * mixer_gain(0x35)};
                if (g[0] != 1.0f || g[1] != 1.0f)
                    for (std::size_t i = from; i < audio_render_.size(); ++i)
                        audio_render_[i] = static_cast<std::int16_t>(
                            std::lround(static_cast<float>(audio_render_[i]) * g[(i - from) & 1]));
            }
            pcm_.mix(opl.samples() - pairs, OplOut::kRate,
                     std::span<std::int16_t>(audio_render_.data() + from, pairs * 2));
        }
        std::unique_lock lock(mu_);
        if (audio_on_) {
            // At most 1 s pending (nobody takes it, e.g. headless): drop the oldest.
            constexpr std::size_t kMax = 2u * OplOut::kRate;
            audio_.insert(audio_.end(), audio_render_.begin(), audio_render_.end());
            if (audio_.size() > kMax)
                audio_.erase(audio_.begin(), audio_.end() - static_cast<std::ptrdiff_t>(kMax));
            audio_render_.clear();
        }
        publish_locked();
        cv_.wait(lock, [&] { return quit_ || ticks_granted_ > 0; });
        if (quit_)
            throw QuitRequest{};
        --ticks_granted_;
    }
    std::lock_guard lock(mu_);
    if (quit_)
        throw QuitRequest{};
}

void Machine::present()
{
    const std::uint64_t boundary = (frame_number_ + 1) * kPitHz / frame_rate_;
    advance(boundary > pit.elapsed() ? boundary - pit.elapsed() : 0); // 0: boundary already passed
}

void Machine::wait_vretrace()
{
    const std::uint64_t now = pit.elapsed();
    const std::uint64_t k = now * kRetraceDen / kRetraceNum + 1;
    const std::uint64_t start = (k * kRetraceNum + kRetraceDen - 1) / kRetraceDen;
    advance(start - now);
}

void Machine::publish_locked()
{
    auto v = vga();
    std::copy_n(v.begin(), published_.vga.size(), published_.vga.begin());
    published_.dac = dac;
    published_.number = ++frame_number_;
    frame_ready_ = true;
    cv_.notify_all();
}

bool Machine::poll_input(InputEvent& ev)
{
    std::lock_guard lock(mu_);
    if (input_.empty())
        return false;
    ev = input_.front();
    input_.pop_front();
    return true;
}

bool Machine::wait_frame(Frame& out)
{
    std::unique_lock lock(mu_);
    cv_.wait(lock, [&] { return quit_ || frame_ready_; });
    if (quit_)
        return false;
    out = published_;
    frame_ready_ = false;
    return true;
}

void Machine::frame_tick()
{
    std::lock_guard lock(mu_);
    // At most one frame in advance: the logic never runs ahead of real time.
    if (ticks_granted_ < 1)
        ++ticks_granted_;
    cv_.notify_all();
}

void Machine::take_audio(std::vector<std::int16_t>& out)
{
    std::lock_guard lock(mu_);
    out.insert(out.end(), audio_.begin(), audio_.end());
    audio_.clear();
}

void Machine::push_input(const InputEvent& ev)
{
    std::lock_guard lock(mu_);
    input_.push_back(ev);
}

void Machine::quit()
{
    std::lock_guard lock(mu_);
    quit_ = true;
    cv_.notify_all();
}

bool Machine::quitting() const
{
    std::lock_guard lock(mu_);
    return quit_;
}

std::array<std::uint8_t, 256 * 3> vga_default_dac()
{
    std::array<std::uint8_t, 256 * 3> d{};
    std::size_t n = 0;
    auto put = [&](std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        d[n++] = r;
        d[n++] = g;
        d[n++] = b;
    };
    static constexpr std::uint8_t kEga[16][3] = {
        {0x00, 0x00, 0x00}, {0x00, 0x00, 0x2A}, {0x00, 0x2A, 0x00}, {0x00, 0x2A, 0x2A},
        {0x2A, 0x00, 0x00}, {0x2A, 0x00, 0x2A}, {0x2A, 0x15, 0x00}, {0x2A, 0x2A, 0x2A},
        {0x15, 0x15, 0x15}, {0x15, 0x15, 0x3F}, {0x15, 0x3F, 0x15}, {0x15, 0x3F, 0x3F},
        {0x3F, 0x15, 0x15}, {0x3F, 0x15, 0x3F}, {0x3F, 0x3F, 0x15}, {0x3F, 0x3F, 0x3F}};
    for (const auto& c : kEga)
        put(c[0], c[1], c[2]);
    static constexpr std::uint8_t kGrey[16] = {0x00, 0x05, 0x08, 0x0B, 0x0E, 0x11, 0x14, 0x18,
                                               0x1C, 0x20, 0x24, 0x28, 0x2D, 0x32, 0x38, 0x3F};
    for (const std::uint8_t g : kGrey)
        put(g, g, g);
    // per circle: low value, three steps, high value
    static constexpr std::uint8_t kSteps[9][5] = {
        {0x00, 0x10, 0x1F, 0x2F, 0x3F}, {0x1F, 0x27, 0x2F, 0x37, 0x3F}, {0x2D, 0x31, 0x36, 0x3A, 0x3F},
        {0x00, 0x07, 0x0E, 0x15, 0x1C}, {0x0E, 0x11, 0x15, 0x18, 0x1C}, {0x14, 0x16, 0x18, 0x1A, 0x1C},
        {0x00, 0x04, 0x08, 0x0C, 0x10}, {0x08, 0x0A, 0x0C, 0x0E, 0x10}, {0x0B, 0x0C, 0x0D, 0x0F, 0x10}};
    for (const auto& s : kSteps) {
        const std::uint8_t lo = s[0], hi = s[4];
        // blue -> magenta -> red -> yellow -> green -> cyan -> blue, 4 entries per sixth
        for (int i = 0; i < 4; ++i)
            put(s[i], lo, hi); // red rises
        for (int i = 0; i < 4; ++i)
            put(hi, lo, s[4 - i]); // blue falls
        for (int i = 0; i < 4; ++i)
            put(hi, s[i], lo); // green rises
        for (int i = 0; i < 4; ++i)
            put(s[4 - i], hi, lo); // red falls
        for (int i = 0; i < 4; ++i)
            put(lo, hi, s[i]); // blue rises
        for (int i = 0; i < 4; ++i)
            put(lo, s[4 - i], hi); // green falls
    }
    return d; // 248…255 stay black
}

} // namespace bifi::core

