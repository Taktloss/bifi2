// Bi-Fi 2 source port – user configuration (key = value text file in the user folder).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

namespace bifi::platform {

struct Config {
    std::filesystem::path data_dir; // folder with BIFI.PAK, chosen by the user
    // Port settings (not original; settings menu F12, docs/modules/settings.md).
    bool sound = true;       // false: no sound card, as the original without a card
    double mouse_scale = 1;  // factor on the host mouse motion (1 = as DOSBox-X)
    bool fullscreen = false;
    int scale = 3;           // window size: 320x240 times this

    // Location: SDL_GetPrefPath("bifi2", "bifi2") + "bifi2.cfg".
    static std::filesystem::path file();
    static Config load();       // missing or unreadable file -> defaults
    bool save() const;
};

} // namespace bifi::platform
