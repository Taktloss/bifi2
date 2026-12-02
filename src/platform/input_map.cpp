// Bi-Fi 2 source port – key and game controller mapping (not original).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/input_map.h"

#include "platform/config.h"
#include "platform/frontend.h"

#include <algorithm>

namespace bifi::platform {

PadAction PadAction::parse(const std::string& s)
{
    PadAction a;
    if (s == "mouse_left")
        a.kind = MouseLeft;
    else if (s == "mouse_right")
        a.kind = MouseRight;
    else if (s == "settings")
        a.kind = Settings;
    else if (s.rfind("key:", 0) == 0) {
        a.key = SDL_GetScancodeFromName(s.c_str() + 4);
        if (a.key != SDL_SCANCODE_UNKNOWN && pc_scancode(a.key))
            a.kind = Key;
        else
            a.key = SDL_SCANCODE_UNKNOWN;
    }
    return a;
}

std::string PadAction::to_string() const
{
    switch (kind) {
    case MouseLeft: return "mouse_left";
    case MouseRight: return "mouse_right";
    case Settings: return "settings";
    case Key: return std::string("key:") + SDL_GetScancodeName(key);
    case None: break;
    }
    return "none";
}

InputMap::InputMap(const Config& cfg)
{
    for (int i = 0; i < SDL_SCANCODE_COUNT; ++i)
        keys_[static_cast<std::size_t>(i)] = static_cast<SDL_Scancode>(i);
    for (const auto& [from, to] : cfg.keys) {
        const SDL_Scancode f = SDL_GetScancodeFromName(from.c_str());
        const SDL_Scancode t = SDL_GetScancodeFromName(to.c_str());
        if (f != SDL_SCANCODE_UNKNOWN && t != SDL_SCANCODE_UNKNOWN)
            keys_[f] = t;
    }
    for (const auto& [name, action] : cfg.pad_buttons) {
        const SDL_GamepadButton b = SDL_GetGamepadButtonFromString(name.c_str());
        if (b != SDL_GAMEPAD_BUTTON_INVALID)
            pad_[static_cast<std::size_t>(b)] = PadAction::parse(action);
    }
}

unsigned InputMap::key(SDL_Scancode sc) const
{
    if (sc <= SDL_SCANCODE_UNKNOWN || sc >= SDL_SCANCODE_COUNT)
        return 0;
    return pc_scancode(keys_[sc]);
}

PadAction InputMap::pad(SDL_GamepadButton b) const
{
    if (b <= SDL_GAMEPAD_BUTTON_INVALID || b >= SDL_GAMEPAD_BUTTON_COUNT)
        return {};
    return pad_[static_cast<std::size_t>(b)];
}

const std::vector<SDL_Scancode>& game_keys()
{
    // Common keys first (Esc opens the game's options menu), then all others in SDL order.
    static const std::vector<SDL_Scancode> keys = [] {
        std::vector<SDL_Scancode> v = {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE,
                                       SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN,   SDL_SCANCODE_LEFT,
                                       SDL_SCANCODE_RIGHT};
        for (int i = SDL_SCANCODE_F1; i <= SDL_SCANCODE_F10; ++i)
            v.push_back(static_cast<SDL_Scancode>(i));
        for (int i = 1; i < SDL_SCANCODE_COUNT; ++i)
            if (pc_scancode(i) && i != SDL_SCANCODE_F12 &&
                std::find(v.begin(), v.end(), static_cast<SDL_Scancode>(i)) == v.end())
                v.push_back(static_cast<SDL_Scancode>(i));
        return v;
    }();
    return keys;
}

const std::vector<SDL_GamepadButton>& pad_buttons()
{
    static const std::vector<SDL_GamepadButton> b = {
        SDL_GAMEPAD_BUTTON_SOUTH,        SDL_GAMEPAD_BUTTON_EAST,          SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,        SDL_GAMEPAD_BUTTON_BACK,          SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        SDL_GAMEPAD_BUTTON_DPAD_UP,      SDL_GAMEPAD_BUTTON_DPAD_DOWN,     SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT,   SDL_GAMEPAD_BUTTON_LEFT_STICK,    SDL_GAMEPAD_BUTTON_RIGHT_STICK};
    return b;
}

std::string key_label(SDL_Scancode sc)
{
    switch (sc) {
    case SDL_SCANCODE_ESCAPE: return "Esc";
    case SDL_SCANCODE_RETURN: return "Eingabe";
    case SDL_SCANCODE_SPACE: return "Leertaste";
    case SDL_SCANCODE_BACKSPACE: return "Rücktaste";
    case SDL_SCANCODE_TAB: return "Tabulator";
    case SDL_SCANCODE_LSHIFT: return "Umschalt links";
    case SDL_SCANCODE_RSHIFT: return "Umschalt rechts";
    case SDL_SCANCODE_LCTRL: return "Strg links";
    case SDL_SCANCODE_RCTRL: return "Strg rechts";
    case SDL_SCANCODE_LALT: return "Alt";
    case SDL_SCANCODE_RALT: return "Alt Gr";
    case SDL_SCANCODE_UP: return "Pfeil hoch";
    case SDL_SCANCODE_DOWN: return "Pfeil runter";
    case SDL_SCANCODE_LEFT: return "Pfeil links";
    case SDL_SCANCODE_RIGHT: return "Pfeil rechts";
    case SDL_SCANCODE_HOME: return "Pos1";
    case SDL_SCANCODE_END: return "Ende";
    case SDL_SCANCODE_PAGEUP: return "Bild hoch";
    case SDL_SCANCODE_PAGEDOWN: return "Bild runter";
    case SDL_SCANCODE_INSERT: return "Einfg";
    case SDL_SCANCODE_DELETE: return "Entf";
    default: break;
    }
    const char* n = SDL_GetScancodeName(sc);
    return n && *n ? n : "?";
}

std::string pad_button_label(SDL_GamepadButton b)
{
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return "A (unten)";
    case SDL_GAMEPAD_BUTTON_EAST: return "B (rechts)";
    case SDL_GAMEPAD_BUTTON_WEST: return "X (links)";
    case SDL_GAMEPAD_BUTTON_NORTH: return "Y (oben)";
    case SDL_GAMEPAD_BUTTON_BACK: return "Back/View";
    case SDL_GAMEPAD_BUTTON_START: return "Start/Menu";
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "LB";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "Steuerkreuz hoch";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "Steuerkreuz runter";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "Steuerkreuz links";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "Steuerkreuz rechts";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "Linker Stick drücken";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "Rechter Stick drücken";
    default: break;
    }
    const char* n = SDL_GetGamepadStringForButton(b);
    return n ? n : "?";
}

std::string pad_action_label(const PadAction& a)
{
    switch (a.kind) {
    case PadAction::MouseLeft: return "Linke Maustaste";
    case PadAction::MouseRight: return "Rechte Maustaste";
    case PadAction::Settings: return "Einstellungen";
    case PadAction::Key: return "Taste " + key_label(a.key);
    case PadAction::None: break;
    }
    return "nichts";
}

} // namespace bifi::platform
