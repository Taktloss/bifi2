// Bi-Fi 2 source port – program entry: locate the original data, open the window.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstring>
#include <optional>
#include <string>

#include "data/manifest.h"
#include "data/pak.h"
#include "platform/config.h"
#include "platform/datapath.h"

namespace {

constexpr int kWidth = 320, kHeight = 200; // VGA mode 13h

void error_box(const std::string& msg)
{
    std::fprintf(stderr, "bifi2: %s\n", msg.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bi-Fi 2", msg.c_str(), nullptr);
}

void usage()
{
    std::printf("Aufruf: bifi2 [--data ORDNER]\n"
                "  --data ORDNER  Ordner mit den Original-Installationsdateien (BIFI.PAK)\n"
                "Ohne Angabe wird der zuletzt gewählte Ordner benutzt oder danach gefragt.\n");
}

// Order: --data, configuration, folder dialog. The original files are never copied;
// only the folder is remembered.
std::optional<std::filesystem::path> locate_data(const std::optional<std::filesystem::path>& arg,
                                                 bifi::platform::Config& cfg)
{
    using namespace bifi::platform;
    if (arg) {
        if (auto pak = find_pak(*arg)) {
            cfg.data_dir = std::filesystem::absolute(*arg);
            cfg.save();
            return pak;
        }
        error_box("Im angegebenen Ordner wurde keine BIFI.PAK gefunden:\n" + arg->string());
        return std::nullopt;
    }
    if (auto pak = find_pak(cfg.data_dir))
        return pak;
    std::filesystem::path start = cfg.data_dir;
    while (true) {
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_INFORMATION, "Bi-Fi 2",
            "Bitte den Ordner mit den Original-Installationsdateien von\n"
            "\"Bi-Fi 2 - Action in Hollywood\" auswählen (er enthält BIFI.PAK).\n\n"
            "Die Spieldaten sind nicht Teil dieses Programms.",
            nullptr);
        auto dir = ask_data_folder(nullptr, start);
        if (!dir)
            return std::nullopt;
        if (auto pak = find_pak(*dir)) {
            cfg.data_dir = *dir;
            if (!cfg.save())
                std::fprintf(stderr, "bifi2: Konfiguration konnte nicht gespeichert werden\n");
            return pak;
        }
        error_box("Dieser Ordner enthält keine BIFI.PAK:\n" + dir->string());
        start = *dir;
    }
}

} // namespace

int main(int argc, char** argv)
{
    std::optional<std::filesystem::path> data_arg;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--data") && i + 1 < argc) {
            data_arg = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[++i]));
        } else if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            usage();
            return 0;
        } else {
            usage();
            return 2;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "bifi2: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    auto cfg = bifi::platform::Config::load();
    auto pak_path = locate_data(data_arg, cfg);
    if (!pak_path) {
        SDL_Quit();
        return 1;
    }

    std::optional<bifi::data::PakArchive> pak;
    try {
        pak = bifi::data::PakArchive::open(*pak_path);
        if (auto problem = bifi::data::check_manifest(*pak); !problem.empty())
            throw bifi::data::DataError("BIFI.PAK passt nicht zur bekannten Version: " + problem);
    } catch (const std::exception& e) {
        error_box(e.what());
        SDL_Quit();
        return 1;
    }

    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    if (!SDL_CreateWindowAndRenderer("Bi-Fi 2 - Action in Hollywood", kWidth * 3, kHeight * 3 * 6 / 5,
                                     SDL_WINDOW_RESIZABLE, &win, &ren)) {
        error_box(std::string("Fenster: ") + SDL_GetError());
        SDL_Quit();
        return 1;
    }
    // 320x200 shown at 4:3 like on a CRT (pixel aspect 5:6).
    SDL_SetRenderLogicalPresentation(ren, kWidth, kHeight * 6 / 5, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
                                         kWidth, kHeight);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);

    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev))
            if (ev.type == SDL_EVENT_QUIT)
                running = false;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
