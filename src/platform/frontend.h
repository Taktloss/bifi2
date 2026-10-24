// Bi-Fi 2 source port – SDL3 frontend: window, frame display, input to the virtual machine.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <string>

#include "core/machine.h"

namespace bifi::platform {

// PC keyboard scancode (set 1) for an SDL scancode; 0 if not mapped. Extended keys (arrows,
// …) are returned as 0xE000 | code.
unsigned pc_scancode(int sdl_scancode);

struct FrontendOptions {
    std::string title = "Bi-Fi 2 - Action in Hollywood";
    int scale = 3;
};

// Runs `logic` on its own thread with `machine` and shows its frames until the window is
// closed or the logic returns. Exceptions from the logic are rethrown here.
void run_frontend(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                  const FrontendOptions& opt = {});

// Headless: runs `logic` until it published frame number `frame_index` (0-based), returns it.
core::Frame capture_frame(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                          unsigned frame_index = 0);
bool save_frame_bmp(const core::Frame& f, const char* path);

} // namespace bifi::platform
