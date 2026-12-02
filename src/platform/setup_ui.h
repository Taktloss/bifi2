// Bi-Fi 2 source port – setup screen (before the game and with F12 in the game; not original,
// replaces PSMCFG4.EXE). Dear ImGui over the SDL renderer. Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace bifi::platform {

struct Config;
class Display;

class SetupUi {
public:
    enum class Mode { Launcher, InGame };
    enum class Result { None, Play, Resume, Quit };

    SetupUi(Display& display, Config& cfg, std::filesystem::path user_dir);
    ~SetupUi();
    SetupUi(const SetupUi&) = delete;
    SetupUi& operator=(const SetupUi&) = delete;

    void open(Mode mode);
    void close(); // saves bifi2.cfg (and the sound fields into an existing PSMCFG4.DAT)
    bool is_open() const { return open_; }
    // Message shown on the data page (e.g. why the data could not be loaded).
    void set_error(std::string msg) { error_ = std::move(msg); }
    bool data_ok() const { return data_ok_; }

    // Event while open. Esc/F12 in the game close the screen (returns Result::Resume).
    Result event(const SDL_Event& ev);
    // Builds and draws one frame of the screen over the current renderer content.
    Result frame();
    // Increments whenever a setting changed (frontend rebuilds input map, mouse factor).
    unsigned generation() const { return generation_; }

private:
    void check_data();
    void update_font();
    void page_data();
    void page_display();
    void page_sound();
    void page_input();
    void changed(bool resize = false);

    Display& display_;
    Config& cfg_;
    std::filesystem::path user_dir_;
    Mode mode_ = Mode::Launcher;
    bool open_ = false;
    bool data_ok_ = false;
    std::string data_status_, error_;
    bool capture_ = false; // waiting for a key to bind
    int font_scale_ = 0;
    unsigned generation_ = 0;
};

// Runs the setup screen before the game until "Spielen" (true) or quit (false).
bool run_setup(Display& display, SetupUi& ui);

} // namespace bifi::platform
