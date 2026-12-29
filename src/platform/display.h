// Bi-Fi 2 source port – window and presentation of the game picture (aspect ratio, scaling,
// filter, tube effect; not original). Docs: docs/modules/settings.md (Darstellung).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "core/machine.h"
#include "platform/upscale.h"

namespace bifi::platform {

struct Config;

class Display {
public:
    // in_game: false = menu before the game (always a window, at least 640x480).
    Display(const Config& cfg, const std::string& title, bool in_game);
    ~Display();
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;

    SDL_Window* window() const { return win_; }
    SDL_Renderer* renderer() const { return ren_; }

    // Window mode and picture settings from the configuration (window size only if `resize`).
    void apply(const Config& cfg, bool resize);
    // Game starts / is over: full screen only applies to the game itself.
    void set_in_game(const Config& cfg, bool in_game);
    // VSync for the frame pacing ("monitor" frame rate); true if the renderer accepted it.
    bool set_vsync(bool on);
    // Refresh rate of the display the window is on (rounded), 0 if unknown.
    int display_rate() const;

    void upload(const core::Frame& f); // VGA + DAC → texture
    void forget_picture() { have_ = false; }
    // Clears and draws the game picture (if any) for the current window size.
    void draw();

private:
    SDL_FRect dest_rect() const;
    SDL_Point window_size(const Config& cfg) const;
    void refresh();                     // last_ → textures for the chosen filter
    void draw_tube(const SDL_FRect& d); // picture tube effect over the picture

    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Texture* tex_ = nullptr;     // 320x200 game picture
    SDL_Texture* pre_ = nullptr;     // even pixels: integer prescaled picture
    int pre_w_ = 0, pre_h_ = 0;
    SDL_Texture* smooth_ = nullptr;  // rounded edges: 1280x800
    Smoother smoother_;
    SDL_Texture* glow_ = nullptr;    // tube effect: blurred picture and line/stripe pattern
    SDL_Texture* tube_ = nullptr;
    int tube_w_ = 0, tube_h_ = 0, tube_strength_ = 0;
    core::Frame last_;
    bool have_ = false;
    bool in_game_ = false;
    int aspect_ = 0, filter_ = 0, scanlines_ = 0;
    bool integer_ = false;
};

} // namespace bifi::platform
