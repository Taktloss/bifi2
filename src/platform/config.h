// Bi-Fi 2 source port – user configuration (key = value text file in the user folder).
// Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace bifi::platform {

struct Config {
    std::filesystem::path data_dir; // folder with BIFI.PAK, chosen by the user
    bool setup_done = false;        // false: the setup screen comes before the game

    // Port settings (not original; setup screen / F12, docs/modules/settings.md).
    // Sound (PSMCFG4.DAT fields applied at each start, RunOptions).
    bool sound = true;       // false: no sound card, as the original without a card
    int card = 4;            // PSMCFG4.DAT +22h: 0 SB 1.x … 4 SB 16 stereo, 5 SB compatible
    bool music = true;       // PSMCFG4.DAT +16h
    bool digital = true;     // PSMCFG4.DAT +1Ah
    bool sound_keys = false; // load(): card/music/digital were in the file (else take them
                             // from an existing PSMCFG4.DAT, import_psmcfg)

    // Display.
    bool fullscreen = false;
    int scale = 3;           // window size: 320x240 times this
    int aspect = 0;          // 0 = 4:3 (pixel aspect 5:6, as on a CRT), 1 = square pixels
    bool integer_scale = false;
    enum Filter { kSharp = 0, kSoft = 1, kEven = 2, kSmooth = 3 };
    int filter = kEven;      // nearest, bilinear, even pixels, rounded edges
    int scanlines = 0;       // picture tube effect, 0–100 %
    int frame_rate = 60;     // frames per second; 0 = monitor rate with VSync

    // Input.
    double mouse_scale = 1;  // factor on the host mouse motion (1 = as DOSBox-X)
    std::vector<std::pair<std::string, std::string>> keys; // SDL key name → SDL key name
    bool pad = true;         // game controller input
    double pad_speed = 8;    // window pixels per frame at 60 Hz at full stick deflection
    std::map<std::string, std::string> pad_buttons; // SDL button name → action

    static constexpr int kFrameRates[] = {60, 70, 75, 120, 144};

    Config();
    // Location: SDL_GetPrefPath("bifi2", "bifi2") + "bifi2.cfg".
    static std::filesystem::path file();
    static Config load();       // missing or unreadable file -> defaults
    bool save() const;
    // PSMCFG4.DAT in `user_dir`: read card/music/digital (if !sound_keys) / write them back
    // into an existing file (the original's own setup file stays consistent).
    void import_psmcfg(const std::filesystem::path& user_dir);
    void export_psmcfg(const std::filesystem::path& user_dir) const;
};

} // namespace bifi::platform
