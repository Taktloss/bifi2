// Bi-Fi 2 source port – program entry: locate the original data, open the window.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

#include "data/manifest.h"
#include "data/pak.h"
#include "data/rib.h"
#include "gfx/palette.h"
#include "viewer/room_view.h"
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
    std::printf("Aufruf: bifi2 [--data ORDNER] [--view-room N]\n"
                "  --data ORDNER   Ordner mit den Original-Installationsdateien (BIFI.PAK)\n"
                "  --view-room N   Raumbetrachter (Entwicklung): Eintrag N aus BFROOM.DAT,\n"
                "                  Pfeiltasten links/rechts blättern\n"
                "  --shot DATEI    Bild als BMP speichern und beenden\n"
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
    int room = 1;
    const char* shot = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--data") && i + 1 < argc) {
            data_arg = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[++i]));
        } else if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) {
            shot = argv[++i];
        } else if (!std::strcmp(argv[i], "--view-room") && i + 1 < argc) {
            room = std::atoi(argv[++i]);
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
    std::optional<bifi::data::FGroup> rooms;
    std::vector<std::uint8_t> cmbmou;
    try {
        pak = bifi::data::PakArchive::open(*pak_path);
        if (auto problem = bifi::data::check_manifest(*pak); !problem.empty())
            throw bifi::data::DataError("BIFI.PAK passt nicht zur bekannten Version: " + problem);
        rooms.emplace(pak->read("RESOURCE/BFROOM.DAT"));
        cmbmou = bifi::data::rib_unpack_file(pak->read("RESOURCE/CMBMOU.DAT"));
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

    // Base palette: CMBMOU.DAT entry 0 (orig: XP01 sys_init 1104:0328…0428, DS:19DC).
    const auto ramps = bifi::gfx::make_default_ramps();
    bifi::gfx::Palette pal;
    bifi::viewer::Screen screen{};
    auto show_room = [&](int n) {
        screen.fill(0);
        pal = bifi::gfx::Palette{};
        try {
            pal.load(bifi::data::memgroup_entries(cmbmou).at(0), ramps);
            auto parts = bifi::data::memgroup_entries(rooms->get(static_cast<std::size_t>(n)));
            if (parts.size() > 5 && !parts[5].empty())
                bifi::viewer::draw_room_background(parts[5], pal, ramps, screen);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "bifi2: Raum %d: %s\n", n, e.what());
        }
        SDL_SetWindowTitle(win, ("Bi-Fi 2 - Raumdaten " + std::to_string(n)).c_str());
    };
    const int room_count = static_cast<int>(rooms->size());
    room = std::clamp(room, 1, room_count - 1);
    show_room(room);

    auto to_xrgb = [&](void* pixels, int pitch) {
        auto up = [](std::uint8_t v) { return static_cast<std::uint32_t>((v << 2) | (v >> 4)); };
        for (int y = 0; y < kHeight; ++y) {
            auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(pixels) + y * pitch);
            for (int x = 0; x < kWidth; ++x) {
                const std::uint8_t* c = &pal.rgb[screen[static_cast<std::size_t>(y * kWidth + x)] * 3];
                row[x] = up(c[0]) << 16 | up(c[1]) << 8 | up(c[2]);
            }
        }
    };
    if (shot) {
        SDL_Surface* surf = SDL_CreateSurface(kWidth, kHeight, SDL_PIXELFORMAT_XRGB8888);
        to_xrgb(surf->pixels, surf->pitch);
        bool ok = SDL_SaveBMP(surf, shot);
        SDL_DestroySurface(surf);
        SDL_Quit();
        return ok ? 0 : 1;
    }

    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT)
                running = false;
            if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE)
                    running = false;
                int step = ev.key.key == SDLK_RIGHT ? 1 : ev.key.key == SDLK_LEFT ? -1 : 0;
                if (step) {
                    room = (room - 1 + step + room_count - 1) % (room_count - 1) + 1;
                    show_room(room);
                }
            }
        }
        void* pixels;
        int pitch;
        if (SDL_LockTexture(tex, nullptr, &pixels, &pitch)) {
            to_xrgb(pixels, pitch);
            SDL_UnlockTexture(tex);
        }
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
