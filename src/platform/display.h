// Bi-Fi 2 source port – window and presentation of the game picture (aspect ratio, scaling,
// filter, scanlines; not original). Docs: docs/modules/settings.md (Darstellung).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "core/machine.h"

namespace bifi::platform {

struct Config;

class Display {
public:
    Display(const Config& cfg, const std::string& title);
    ~Display();
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    SDL_Window* window() const { return win_; }
    SDL_Renderer* renderer() const { return ren_; }

    // Window mode and picture settings from the configuration (fullscreen, window size only
    // if `resize`, aspect, integer scaling, filter, scanlines).
    void apply(const Config& cfg, bool resize);
    // VSync for the frame pacing ("monitor" frame rate); true if the renderer accepted it.
    bool set_vsync(bool on);
    // Refresh rate of the display the window is on (rounded), 0 if unknown.
    int display_rate() const;

    void upload(const core::Frame& f); // VGA + DAC → texture
    bool has_picture() const { return have_; }
    // Clears and draws the game picture (if any) for the current window size.
    void draw();

private:
    SDL_FRect dest_rect() const;

    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Texture* tex_ = nullptr;     // 320x200 game picture
    SDL_Texture* pre_ = nullptr;     // sharp-bilinear: integer prescaled picture
    int pre_w_ = 0, pre_h_ = 0;
    bool have_ = false;
    int aspect_ = 0, filter_ = 0, scanlines_ = 0;
    bool integer_ = false;
};

} // namespace bifi::platform
