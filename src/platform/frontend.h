// Bi-Fi 2 source port – SDL3 frontend: window, frame display, input to the virtual machine.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <functional>
#include <cstdint>
#include <string>
#include <vector>

#include "core/machine.h"

namespace bifi::platform {

// PC keyboard scancode (set 1) for an SDL scancode; 0 if not mapped. Extended keys (arrows,
// …) are returned as 0xE000 | code.
unsigned pc_scancode(int sdl_scancode);

struct Config;
class Display;
class SetupUi;

struct FrontendOptions {
    bool audio = true;      // FM output (Machine::opl) through the default playback device
    double mouse_scale = 0; // factor on the host mouse motion; 0 = from the configuration
    int frame_rate = 60;    // the Machine's frame rate (pacing without VSync, stick speed)
    bool vsync = false;     // the display paces (frame rate = monitor rate)
};

// Runs `logic` on its own thread with `machine` and shows its frames in `display` until the
// window is closed or the logic returns. F12 opens `ui` over the stopped game (settings are
// saved in `cfg`). Exceptions from the logic are rethrown here. False if the user closed the
// window, true if the game ended (by itself or from the menu).
bool run_frontend(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                  Display& display, Config& cfg, SetupUi& ui, const FrontendOptions& opt);

// Headless: runs `logic` until it published frame number `frame_index` (0-based), returns it.
// kFrameEnd: runs until the logic ends by itself and returns the last published frame.
// With `audio`: FM output is rendered and collected there (stereo int16, OplOut::kRate).
inline constexpr unsigned kFrameEnd = ~0u;
core::Frame capture_frame(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                          unsigned frame_index = 0, std::vector<std::int16_t>* audio = nullptr);
bool save_wav(const std::vector<std::int16_t>& samples, unsigned rate, const char* path);
bool save_frame_bmp(const core::Frame& f, const char* path);

} // namespace bifi::platform
