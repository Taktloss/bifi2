// Bi-Fi 2 source port – main menu, settings and setup (before the game and with F12 in the
// game; not original, replaces PSMCFG4.EXE). Rows and input: menu.h. Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "platform/menu.h"

namespace bifi::platform {

struct Config;
class Display;

class SetupUi {
public:
    enum class Mode { Launcher, InGame };
    enum class Result { None, Play, Resume, Quit };
    enum class Page { Home, Settings, Setup, Folders, Pick, Capture, Leave };

    SetupUi(Display& display, Config& cfg, std::filesystem::path user_dir);
    ~SetupUi();
    SetupUi(const SetupUi&) = delete;
    SetupUi& operator=(const SetupUi&) = delete;

    void open(Mode mode, Page page = Page::Home);
    void close(); // saves bifi2.cfg (and the sound fields into an existing PSMCFG4.DAT)
    bool is_open() const { return open_; }
    // Message shown on the setup page (e.g. why the data could not be loaded).
    void set_error(std::string msg) { error_ = std::move(msg); }
    bool data_ok() const { return data_ok_; }

    // Event while open. F12 in the game closes the menu (returns Result::Resume).
    Result event(const SDL_Event& ev);
    // Builds and draws one frame of the menu over the current renderer content.
    Result frame();
    // Increments whenever a setting changed (frontend rebuilds input map, mouse factor).
    unsigned generation() const { return generation_; }

    // For the tests: page and marked row.
    Page page() const { return page_; }
    const std::string& marked_label() const { return menu_.marked_label(); }
    // Folder page: starts there instead of at the list of places.
    void show_folder(const std::filesystem::path& dir);

private:
    struct Option {
        std::string label;
        std::function<void()> take;
    };

    // Is there a usable BIFI.PAK? Otherwise `why` says what is wrong.
    static bool probe(const std::filesystem::path& dir, std::string& why);
    void check_data();
    void changed(bool resize = false);
    void go(Page page) { page_ = page; }
    void go_back();
    void take_folder();
    void pick(std::string title, std::vector<Option> options, int current);
    void start_capture();

    MenuPage build();
    void build_home(MenuPage& p);
    void build_settings(MenuPage& p);
    void rows_picture(std::vector<MenuRow>& rows);
    void rows_sound(std::vector<MenuRow>& rows);
    void rows_input(std::vector<MenuRow>& rows);
    void rows_pad(std::vector<MenuRow>& rows);
    void build_setup(MenuPage& p);
    void build_folders(MenuPage& p);

    Display& display_;
    Config& cfg_;
    std::filesystem::path user_dir_;
    Menu menu_;
    Mode mode_ = Mode::Launcher;
    Page page_ = Page::Home;
    Page folders_from_ = Page::Home;
    bool open_ = false;
    Result result_ = Result::None;
    bool data_ok_ = false;
    std::string data_status_, error_;
    int tab_ = 0;
    unsigned generation_ = 0;
    Uint64 opened_at_ = 0;

    // Folder page: visited folders, empty = list of places
    std::vector<std::filesystem::path> trail_;
    std::vector<MenuRow> folder_rows_; // read once per folder
    std::string folder_error_;
    void read_folder();

    std::string pick_title_;
    std::vector<Option> pick_options_;
    int pick_current_ = 0;
    Uint64 capture_until_ = 0;
};

// Runs the menu before the game until "Spielen" (true) or quit (false).
bool run_menu(Display& display, SetupUi& ui, SetupUi::Page page);

} // namespace bifi::platform
