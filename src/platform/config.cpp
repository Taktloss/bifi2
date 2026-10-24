// Bi-Fi 2 source port – user configuration (key = value text file in the user folder).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/config.h"

#include <SDL3/SDL.h>

#include <fstream>

namespace bifi::platform {

namespace {

std::string trim(std::string s)
{
    const char* ws = " \t\r\n";
    s.erase(0, s.find_first_not_of(ws));
    s.erase(s.find_last_not_of(ws) + 1);
    return s;
}

} // namespace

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
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
            continue;
        std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "data_dir")
            c.data_dir = std::filesystem::path(reinterpret_cast<const char8_t*>(value.c_str()));
    }
    return c;
}

bool Config::save() const
{
    std::ofstream f(file());
    if (!f)
        return false;
    auto dir = data_dir.u8string();
    f << "# Bi-Fi 2 source port\n";
    f << "data_dir = " << std::string(dir.begin(), dir.end()) << "\n";
    return static_cast<bool>(f);
}

} // namespace bifi::platform
