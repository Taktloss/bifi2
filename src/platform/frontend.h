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

struct FrontendOptions {
    std::string title = "Bi-Fi 2 - Action in Hollywood";
    int scale = 3;
    bool fullscreen = false;
    bool audio = true; // FM output (Machine::opl) through the default playback device
    double mouse_scale = 1; // factor on the host mouse motion (not original)
    // Settings menu (F12): with a configuration; it is saved when the menu closes.
    Config* config = nullptr;
    std::filesystem::path user_dir; // folder of PSMCFG4.DAT
};

// Runs `logic` on its own thread with `machine` and shows its frames until the window is
// closed or the logic returns. Exceptions from the logic are rethrown here.
void run_frontend(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                  const FrontendOptions& opt = {});

// Headless: runs `logic` until it published frame number `frame_index` (0-based), returns it.
// kFrameEnd: runs until the logic ends by itself and returns the last published frame.
// With `audio`: FM output is rendered and collected there (stereo int16, OplOut::kRate).
inline constexpr unsigned kFrameEnd = ~0u;
core::Frame capture_frame(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                          unsigned frame_index = 0, std::vector<std::int16_t>* audio = nullptr);
bool save_wav(const std::vector<std::int16_t>& samples, unsigned rate, const char* path);
bool save_frame_bmp(const core::Frame& f, const char* path);

} // namespace bifi::platform
