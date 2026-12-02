// Bi-Fi 2 source port – settings menu (F12, not original): sound card as the original setup
// program PSMCFG4.EXE writes it to PSMCFG4.DAT, plus port settings in bifi2.cfg.
// Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "platform/config.h"

namespace bifi::platform {

class SettingsMenu {
public:
    // `user_dir`: folder of PSMCFG4.DAT (the game's user directory, core::Vfs).
    SettingsMenu(Config& cfg, std::filesystem::path user_dir, SDL_Window* win);

    bool is_open() const { return open_; }
    void open();
    void close(); // saves bifi2.cfg and PSMCFG4.DAT

    // Event while open (key, mouse in logical coordinates 320x240). Returns false when the
    // menu closed itself (Esc, F12, „Zurück zum Spiel“).
    bool event(const SDL_Event& ev);
    // Draws the menu over the current picture (logical size 320x240).
    void render(SDL_Renderer* ren) const;

    // Live effects for the frontend.
    double mouse_scale() const { return cfg_.mouse_scale; }

private:
    enum Item { Card, Music, Digital, Mouse, Fullscreen, Scale, DataDir, Back, Count };
    std::string label(int item) const;
    std::string value(int item) const;
    void change(int item, int dir); // dir +1/−1; 0 = Enter
    bool psm_ok() const { return psm_.size() >= 0x24; }
    int card() const; // −1 = none, else PSMCFG4.DAT +22h
    void apply_window();

    Config& cfg_;
    std::filesystem::path psm_path_;
    SDL_Window* win_;
    std::vector<std::uint8_t> psm_; // PSMCFG4.DAT (empty: not yet written by the game)
    bool open_ = false;
    int sel_ = 0;
    bool psm_dirty_ = false;
};

// Key that opens and closes the menu (the game itself uses only F1–F10).
inline constexpr SDL_Scancode kSettingsKey = SDL_SCANCODE_F12;

} // namespace bifi::platform
