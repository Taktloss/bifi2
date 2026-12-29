// Bi-Fi 2 source port – folders for the menu's own folder page.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/folder_list.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <system_error>

namespace bifi::platform {

namespace fs = std::filesystem;

std::string path_text(const fs::path& p)
{
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

std::vector<Place> folder_places(const fs::path& current)
{
    std::vector<Place> places;
    auto add = [&](std::string label, const fs::path& p) {
        std::error_code ec;
        if (p.empty() || !fs::is_directory(p, ec))
            return;
        if (std::none_of(places.begin(), places.end(), [&](const Place& o) { return o.path == p; }))
            places.push_back({std::move(label), p});
    };
    auto user = [&](const char* label, SDL_Folder which) {
        if (const char* p = SDL_GetUserFolder(which)) {
            fs::path dir(reinterpret_cast<const char8_t*>(p));
            if (!dir.has_filename()) // SDL returns a trailing slash
                dir = dir.parent_path();
            add(label, dir);
        }
    };
    add("Bisheriger Ordner", current);
    user("Persönlicher Ordner", SDL_FOLDER_HOME);
    user("Downloads", SDL_FOLDER_DOWNLOADS);
    user("Dokumente", SDL_FOLDER_DOCUMENTS);
    user("Schreibtisch", SDL_FOLDER_DESKTOP);
#ifdef _WIN32
    for (char c = 'C'; c <= 'Z'; ++c)
        add(std::string("Laufwerk ") + c + ":", fs::path(std::string(1, c) + ":\\"));
#else
    const char* name = SDL_getenv("USER");
    for (const fs::path& base : {fs::path("/run/media") / (name ? name : ""), fs::path("/media") / (name ? name : ""),
                                 fs::path("/mnt"), fs::path("/Volumes")}) {
        std::vector<fs::path> drives;
        if (list_folders(base, drives))
            for (const auto& d : drives)
                add("Laufwerk " + path_text(d.filename()), d);
    }
    add("Ganzer Rechner", "/");
#endif
    return places;
}

bool list_folders(const fs::path& dir, std::vector<fs::path>& out)
{
    out.clear();
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec)
        return false;
    for (const fs::directory_iterator end; it != end; it.increment(ec)) {
        if (ec)
            break;
        std::error_code e2;
        const std::string name = path_text(it->path().filename());
        if (!name.empty() && name[0] != '.' && name[0] != '$' && it->is_directory(e2))
            out.push_back(it->path());
    }
    std::sort(out.begin(), out.end(), [](const fs::path& a, const fs::path& b) {
        return SDL_strcasecmp(path_text(a.filename()).c_str(), path_text(b.filename()).c_str()) < 0;
    });
    return true;
}

} // namespace bifi::platform
