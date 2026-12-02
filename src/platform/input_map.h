// Bi-Fi 2 source port – key and game controller mapping (not original).
// Docs: docs/modules/settings.md (Eingabe).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <string>
#include <vector>

namespace bifi::platform {

struct Config;

struct PadAction {
    enum Kind { None, MouseLeft, MouseRight, Settings, Key } kind = None;
    SDL_Scancode key = SDL_SCANCODE_UNKNOWN; // with Key: acts as this keyboard key

    static PadAction parse(const std::string& s); // "none", "mouse_left", …, "key:Escape"
    std::string to_string() const;
};

// Lookup tables built from the configuration (rebuilt when the settings change).
class InputMap {
public:
    explicit InputMap(const Config& cfg);
    // PC scancode (set 1, 0xE0xx extended) the host key acts as; 0 = none.
    unsigned key(SDL_Scancode sc) const;
    PadAction pad(SDL_GamepadButton b) const;

private:
    std::array<SDL_Scancode, SDL_SCANCODE_COUNT> keys_{};
    std::array<PadAction, SDL_GAMEPAD_BUTTON_COUNT> pad_{};
};

// Keys the game can receive (pc_scancode ≠ 0), for the setup's target list.
const std::vector<SDL_Scancode>& game_keys();
// Buttons shown in the setup (SDL names as in bifi2.cfg).
const std::vector<SDL_GamepadButton>& pad_buttons();
// German display names.
std::string key_label(SDL_Scancode sc);
std::string pad_button_label(SDL_GamepadButton b);
std::string pad_action_label(const PadAction& a);

} // namespace bifi::platform
