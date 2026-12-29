// Bi-Fi 2 source port – menu pages made of rows, for the main menu, the setup and F12.
// Mouse, keyboard and game controller share exactly one marked row; the device used last sets
// it. Docs: docs/modules/settings.md (Bedienung).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "platform/menu_look.h"

namespace bifi::platform {

struct MenuRow {
    enum Kind { Entry, Action, Choice, Toggle, Slider, Text } kind = Action;
    enum Tone { Normal, Good, Bad } tone = Normal; // Text
    std::string label, value, help;
    bool enabled = true;
    bool on = false;    // Toggle
    float fraction = 0; // Slider 0–1
    std::function<void()> accept;     // Enter, A, click
    std::function<void(int)> step;    // left/right: -1/+1
    std::function<void(float)> slide; // Slider with the mouse
    std::string accept_hint = "Auswählen";
};

struct MenuPage {
    std::string id;    // the marked row is remembered per id
    std::string title; // empty: start page with the clapperboard
    std::vector<std::string> tabs;
    int tab = 0;
    std::function<void(int)> on_tab;
    std::vector<MenuRow> rows;
    std::string message; // instead of the help of the marked row
    std::string status;  // bottom left
    bool can_go_back = true;
    bool over_game = false; // darkened game picture behind the page
};

class Menu {
public:
    enum class Device { Keyboard, Mouse, Pad };

    ~Menu();
    void event(const SDL_Event& ev);
    // Input and drawing for one frame, between ImGui::NewFrame and Render.
    // True if "back" was pressed.
    bool frame(const look::Frame& f, const MenuPage& page, double seconds);
    // Forget pending input (page opened or closed).
    void reset();
    void mark(const std::string& page, int row) { marks_[page] = {row, 0}; }
    void open_pad();
    const std::string& marked_label() const { return marked_label_; }

private:
    enum class Act { Up, Down, Left, Right, Accept, Back, PrevTab, NextTab, Click, Move, Release, Wheel };
    struct Input {
        Act act;
        float x = 0, y = 0;
    };
    struct Mark {
        int row = 0;
        float scroll = 0;
    };
    struct Box {
        float x, y, w, h;
        bool hit(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    };

    void push(Act a, Device d);
    void repeat_pad();
    void draw_hints(const look::Frame& f, const MenuPage& page, const MenuRow* row);
    void draw_row(const look::Frame& f, const MenuRow& r, const Box& b, bool marked);

    std::deque<Input> queue_;
    std::map<std::string, Mark> marks_;
    Device device_ = Device::Keyboard;
    float mouse_x_ = -1, mouse_y_ = -1;
    bool mouse_known_ = false;
    int dragging_ = -1;
    std::string page_, marked_label_;
    // Controller: direction held (button or stick) with key repeat
    SDL_Gamepad* pad_ = nullptr;
    int held_ = 0; // 0 none, else Act + 1
    bool held_stick_ = false;
    Uint64 repeat_at_ = 0;
};

} // namespace bifi::platform
