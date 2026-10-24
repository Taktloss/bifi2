// Bi-Fi 2 source port – user configuration (key = value text file in the user folder).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

namespace bifi::platform {

struct Config {
    std::filesystem::path data_dir; // folder with BIFI.PAK, chosen by the user

    // Location: SDL_GetPrefPath("bifi2", "bifi2") + "bifi2.cfg".
    static std::filesystem::path file();
    static Config load();       // missing or unreadable file -> defaults
    bool save() const;
};

} // namespace bifi::platform
