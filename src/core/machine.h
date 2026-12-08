// Bi-Fi 2 source port – the virtual machine the ported game code runs on: VGA memory and
// DAC, virtual time (PIT) and input. The game logic runs in its own thread (docs/ARCHITECTURE.md
// §2/§3); the platform thread shows published frames and feeds input.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <vector>
#include <mutex>
#include <span>

#include "core/dosmem.h"
#include "core/rng.h"
#include "core/opl.h"
#include "core/pchw.h"
#include "core/pcm.h"
#include "core/vtime.h"

namespace bifi::core {

// Thrown inside the logic thread when the user closes the window; unwinds the game code.
struct QuitRequest {};

struct Frame {
    std::array<std::uint8_t, 320 * 200> vga{};  // A000:0000
    std::array<std::uint8_t, 256 * 3> dac{};    // 6-bit RGB
    std::uint64_t number = 0;
};

// Raw input as the original hardware would deliver it (translated by the platform layer).
struct InputEvent {
    enum class Type { MouseMove, MouseButton, Key } type;
    int a = 0, b = 0; // MouseMove: dx, dy (mickeys); MouseButton: button, down; Key: scancode, down
};

class Machine {
public:
    explicit Machine(unsigned frame_rate = 60) : frame_rate_(frame_rate)
    {
        pit.set_bios_area(mem.span_linear(0x46C, 4).data()); // BIOS clock 0040:006C
    }

    // ---- used by the game logic thread ----
    DosMemory mem;
    // Video memory = segment A000 of `mem` (64 KiB; the visible 320×200 screen is the first
    // 64000 bytes, the rest is off-screen RAM the original's unclipped routines may use).
    std::span<std::uint8_t, 0x10000> vga() { return std::span<std::uint8_t, 0x10000>(mem.span_linear(0xA0000, 0x10000)); }
    std::array<std::uint8_t, 256 * 3> dac{};
    VirtualPit pit;
    OplOut opl; // FM chip (written by the sound driver through Xp01::hw_opl_write)
    // Emulated sound card hardware (PIC, DMA, PIT 2, SB16); active after enable_hw(). Its
    // interrupts run on the logic thread at their virtual time (inside advance()).
    PcHw hw{mem};
    void enable_hw();
    GameRng rng;

    // Let virtual time pass. Each crossed frame boundary publishes the VGA/DAC state and waits
    // for the platform's frame clock. Throws QuitRequest after quit().
    void advance(std::uint64_t pit_ticks);
    // Advance to the next frame boundary (the original showed a finished frame).
    void present();
    // Advance to the start of the next VGA vertical retrace (mode 13h: 25.175 MHz dot clock,
    // 800 × 449 dots per frame = 70.086 Hz, independent of the frame rate; measured on the
    // original: docs/modules/settings.md). Retrace k starts at ⌈k · kRetraceNum / kRetraceDen⌉
    // PIT ticks; a wait that starts exactly at a retrace start waits for the next one (the
    // original waits for the end of the current retrace first).
    void wait_vretrace();
    static constexpr std::uint64_t kRetraceNum = 1796ull * 1193182ull; // 800·449/25175000 s
    static constexpr std::uint64_t kRetraceDen = 125875;                // = 1796/125875 s
    // CPU cost of one iteration of an original busy-wait loop (virtual CPU speed).
    void spend_cpu() { advance(cpu_cost_); }
    void set_cpu_cost(std::uint32_t ticks) { cpu_cost_ = ticks; }
    // Next input event, if any (non-blocking).
    bool poll_input(InputEvent& ev);
    // OPL write at the current virtual time (ignored while no audio output is attached).
    void opl_write(std::uint16_t port, std::uint8_t reg, std::uint8_t val)
    {
        if (audio_on_)
            opl.write(pit.elapsed(), port, reg, val);
    }

    // ---- used by the platform thread ----
    // Blocks until a new frame is published (or quit); returns false after quit.
    bool wait_frame(Frame& out);
    // Releases the logic thread for the next frame period. Call after wait_frame() returned
    // the current frame (once per real frame); the logic never runs ahead.
    void frame_tick();
    void push_input(const InputEvent& ev);
    // Audio output attached (before the logic starts): from then on every frame boundary
    // renders the FM output of the elapsed virtual time.
    void set_audio(bool on) { audio_on_ = on; }
    // Moves the rendered stereo samples (int16, OplOut::kRate) to `out` (appends).
    void take_audio(std::vector<std::int16_t>& out);
    void quit();
    bool quitting() const;


private:
    void publish_locked();
    void hw_events();
    float mixer_gain(std::uint8_t reg) const;

    const unsigned frame_rate_;
    std::uint32_t cpu_cost_ = 2386; // default: one IRQ period per busy-wait iteration
    std::uint64_t frame_number_ = 0; // frames published so far

    mutable std::mutex mu_;
    std::condition_variable cv_;
    Frame published_{};
    bool frame_ready_ = false;
    unsigned ticks_granted_ = 0;
    bool quit_ = false;
    std::deque<InputEvent> input_;
    bool audio_on_ = false;
    bool hw_on_ = false;
    PcmOut pcm_; // logic thread
    std::vector<std::int16_t> audio_render_; // logic thread
    std::vector<std::int16_t> audio_;        // published, guarded by mu_
};

// Default DAC of the VGA BIOS after INT 10h AX=0013h (6-bit RGB): 16 EGA colours, 16 grey
// steps, 9 hue circles of 24 entries (3 intensities x 3 saturations), 8 x black. The game
// never sets some entries (e.g. 64-79), there the original keeps these values
// (docs/modules/sysinit.md, Videomodus).
std::array<std::uint8_t, 256 * 3> vga_default_dac();

} // namespace bifi::core
