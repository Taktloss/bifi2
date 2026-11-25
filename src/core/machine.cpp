// Bi-Fi 2 source port – virtual machine (VGA, DAC, time, input) between logic and platform.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/machine.h"

#include <algorithm>

namespace bifi::core {

void Machine::advance(std::uint64_t pit_ticks)
{
    while (pit_ticks) {
        // Frame boundaries lie exactly at n * kPitHz / frame_rate (no drift).
        const std::uint64_t boundary = (frame_number_ + 1) * kPitHz / frame_rate_;
        const std::uint64_t now = pit.elapsed();
        std::uint64_t step = std::min(pit_ticks, boundary - now);
        pit.advance(step);
        pit_ticks -= step;
        if (pit.elapsed() < boundary)
            break;
        // Frame boundary: publish and wait until the platform grants the next period.
        if (audio_on_)
            opl.render_until(boundary, audio_render_);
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
    advance(boundary - pit.elapsed());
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

} // namespace bifi::core
