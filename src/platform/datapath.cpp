// Bi-Fi 2 source port – locating the user's original game files.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/datapath.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <system_error>

namespace bifi::platform {

std::optional<std::filesystem::path> find_pak(const std::filesystem::path& dir)
{
    std::error_code ec;
    if (dir.empty() || !std::filesystem::is_directory(dir, ec))
        return std::nullopt;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        auto name = e.path().filename().u8string();
        std::string upper(name.begin(), name.end());
        std::transform(upper.begin(), upper.end(), upper.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        if (upper == "BIFI.PAK" && e.is_regular_file(ec))
            return e.path();
    }
    return std::nullopt;
}

namespace {

// Heap-allocated: if the program quits while the dialog is still open, the callback
// may arrive after ask_data_folder() returned and then frees the state itself.
struct DialogResult {
    bool done = false;
    bool abandoned = false;
    std::optional<std::filesystem::path> path;
};

void SDLCALL on_folder(void* userdata, const char* const* filelist, int /*filter*/)
{
    auto* r = static_cast<DialogResult*>(userdata);
    if (r->abandoned) {
        delete r;
        return;
    }
    if (filelist && filelist[0])
        r->path = std::filesystem::path(reinterpret_cast<const char8_t*>(filelist[0]));
    r->done = true;
}

} // namespace

std::optional<std::filesystem::path> ask_data_folder(SDL_Window* parent,
                                                     const std::filesystem::path& start)
{
    auto* r = new DialogResult;
    auto s = start.u8string();
    std::string start_str(s.begin(), s.end());
    SDL_ShowOpenFolderDialog(on_folder, r, parent, start_str.empty() ? nullptr : start_str.c_str(),
                             false);
    while (!r->done) {
        SDL_Event ev;
        if (SDL_WaitEventTimeout(&ev, 50) && ev.type == SDL_EVENT_QUIT) {
            r->abandoned = true;
            return std::nullopt;
        }
    }
    auto path = std::move(r->path);
    delete r;
    return path;
}

} // namespace bifi::platform
