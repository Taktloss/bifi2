// Bi-Fi 2 source port – user configuration (key = value text file in the user folder).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/config.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>

namespace bifi::platform {

namespace {

std::string trim(std::string s)
{
    const char* ws = " \t\r\n";
    s.erase(0, s.find_first_not_of(ws));
    s.erase(s.find_last_not_of(ws) + 1);
    return s;
}

int to_int(const std::string& v, int lo, int hi, int def)
{
    char* end = nullptr;
    const long n = std::strtol(v.c_str(), &end, 10);
    if (end == v.c_str() || *end)
        return def;
    return static_cast<int>(std::clamp<long>(n, lo, hi));
}

double to_double(const std::string& v, double lo, double hi, double def)
{
    char* end = nullptr;
    const double d = std::strtod(v.c_str(), &end);
    if (end == v.c_str() || *end)
        return def;
    return std::clamp(d, lo, hi);
}

} // namespace

Config::Config()
{
    pad_buttons = {{"a", "mouse_left"}, {"b", "mouse_right"}, {"start", "key:Escape"},
                   {"back", "settings"}};
}

std::filesystem::path Config::file()
{
    char* pref = SDL_GetPrefPath("bifi2", "bifi2");
    if (!pref)
        return "bifi2.cfg";
    std::filesystem::path p = std::filesystem::path(reinterpret_cast<const char8_t*>(pref)) / "bifi2.cfg";
    SDL_free(pref);
    return p;
}

Config Config::load()
{
    Config c;
    std::ifstream f(file());
    std::string line;
    bool keys_seen = false, any = false;
    int version = 1; // files before the main menu have no version line
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
            continue;
        std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        any = true;
        if (key == "version")
            version = to_int(value, 1, 1000, version);
        else if (key == "data_dir")
            c.data_dir = std::filesystem::path(reinterpret_cast<const char8_t*>(value.c_str()));
        else if (key == "setup_done")
            c.setup_done = value == "1";
        else if (key == "sound")
            c.sound = value != "0";
        else if (key == "card")
            c.card = to_int(value, 0, 5, c.card), c.sound_keys = true;
        else if (key == "music")
            c.music = value != "0", c.sound_keys = true;
        else if (key == "digital")
            c.digital = value != "0", c.sound_keys = true;
        else if (key == "mouse_scale")
            c.mouse_scale = to_double(value, 0.25, 4.0, c.mouse_scale);
        else if (key == "fullscreen")
            c.fullscreen = value == "1";
        else if (key == "scale")
            c.scale = to_int(value, 1, 8, c.scale);
        else if (key == "aspect")
            c.aspect = to_int(value, 0, 1, c.aspect);
        else if (key == "integer_scale")
            c.integer_scale = value == "1";
        else if (key == "filter")
            c.filter = to_int(value, 0, 3, c.filter);
        else if (key == "scanlines")
            c.scanlines = to_int(value, 0, 100, c.scanlines);
        else if (key == "frame_rate") {
            const int r = to_int(value, 0, 1000, c.frame_rate);
            if (r == 0 || std::find(std::begin(kFrameRates), std::end(kFrameRates), r) != std::end(kFrameRates))
                c.frame_rate = r;
        } else if (key == "pad")
            c.pad = value != "0";
        else if (key == "pad_speed")
            c.pad_speed = to_double(value, 1, 40, c.pad_speed);
        else if (key.rfind("pad.", 0) == 0 && key.size() > 4)
            c.pad_buttons[key.substr(4)] = value;
        else if (key == "key") {
            // "key = Source > Target"; an empty "key =" keeps the list empty
            if (!keys_seen)
                c.keys.clear();
            keys_seen = true;
            const auto gt = value.find('>');
            if (gt != std::string::npos) {
                std::string from = trim(value.substr(0, gt)), to = trim(value.substr(gt + 1));
                if (!from.empty() && !to.empty())
                    c.keys.emplace_back(from, to);
            }
        }
    }
    // Once (user decision 2026-12-29): the former default "sharp" becomes "even pixels".
    if (any && version < 2 && c.filter == kSharp)
        c.filter = kEven;
    return c;
}

bool Config::save() const
{
    std::ofstream f(file());
    if (!f)
        return false;
    auto dir = data_dir.u8string();
    f << "# Bi-Fi 2 source port (docs/modules/settings.md)\n";
    f << "version = 2\n";
    f << "data_dir = " << std::string(dir.begin(), dir.end()) << "\n";
    f << "setup_done = " << (setup_done ? 1 : 0) << "\n";
    f << "sound = " << (sound ? 1 : 0) << "\n";
    f << "card = " << card << "\n";
    f << "music = " << (music ? 1 : 0) << "\n";
    f << "digital = " << (digital ? 1 : 0) << "\n";
    f << "fullscreen = " << (fullscreen ? 1 : 0) << "\n";
    f << "scale = " << scale << "\n";
    f << "aspect = " << aspect << "\n";
    f << "integer_scale = " << (integer_scale ? 1 : 0) << "\n";
    f << "filter = " << filter << "\n";
    f << "scanlines = " << scanlines << "\n";
    f << "frame_rate = " << frame_rate << "\n";
    f << "mouse_scale = " << mouse_scale << "\n";
    f << "pad = " << (pad ? 1 : 0) << "\n";
    f << "pad_speed = " << pad_speed << "\n";
    for (const auto& [button, action] : pad_buttons)
        f << "pad." << button << " = " << action << "\n";
    if (keys.empty())
        f << "key =\n";
    for (const auto& [from, to] : keys)
        f << "key = " << from << " > " << to << "\n";
    return static_cast<bool>(f);
}

// PSMCFG4.DAT (docs/STRUCTURES.md): +16h music on, +1Ah digital on, +22h card type 0–5.
namespace {
constexpr std::size_t kPsmMusic = 0x16, kPsmDigital = 0x1A, kPsmType = 0x22, kPsmSize = 0x24;

std::vector<char> read_psm(const std::filesystem::path& p)
{
    std::ifstream f(p, std::ios::binary);
    std::vector<char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return d;
}

int u16(const std::vector<char>& d, std::size_t o)
{
    return static_cast<unsigned char>(d[o]) | static_cast<unsigned char>(d[o + 1]) << 8;
}

void set16(std::vector<char>& d, std::size_t o, int v)
{
    d[o] = static_cast<char>(v & 0xFF);
    d[o + 1] = static_cast<char>((v >> 8) & 0xFF);
}
} // namespace

void Config::import_psmcfg(const std::filesystem::path& user_dir)
{
    if (sound_keys)
        return;
    const auto d = read_psm(user_dir / "PSMCFG4.DAT");
    if (d.size() < kPsmSize)
        return;
    card = std::clamp(u16(d, kPsmType), 0, 5);
    music = u16(d, kPsmMusic) == 1;
    digital = u16(d, kPsmDigital) == 1;
}

void Config::export_psmcfg(const std::filesystem::path& user_dir) const
{
    const auto path = user_dir / "PSMCFG4.DAT";
    auto d = read_psm(path);
    if (d.size() < kPsmSize)
        return; // not written yet: the first game start creates it (runner ensure_psmcfg)
    const auto old = d;
    set16(d, kPsmType, card);
    set16(d, kPsmMusic, music ? 1 : 0);
    set16(d, kPsmDigital, digital ? 1 : 0);
    if (d == old)
        return;
    std::ofstream f(path, std::ios::binary);
    f.write(d.data(), static_cast<std::streamsize>(d.size()));
}

} // namespace bifi::platform
