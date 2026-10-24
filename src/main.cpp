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

#include "core/machine.h"
#include "data/manifest.h"
#include "data/pak.h"
#include "data/rib.h"
#include "viewer/room_view.h"
#include "platform/config.h"
#include "platform/datapath.h"
#include "platform/frontend.h"

namespace {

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

    std::vector<std::vector<std::uint8_t>> rooms;
    std::vector<std::uint8_t> cmbmou;
    try {
        auto pak = bifi::data::PakArchive::open(*pak_path);
        if (auto problem = bifi::data::check_manifest(pak); !problem.empty())
            throw bifi::data::DataError("BIFI.PAK passt nicht zur bekannten Version: " + problem);
        bifi::data::FGroup bfroom(pak.read("RESOURCE/BFROOM.DAT"));
        for (std::size_t i = 0; i < bfroom.size(); ++i)
            rooms.push_back(bfroom.get(i));
        cmbmou = bifi::data::rib_unpack_file(pak.read("RESOURCE/CMBMOU.DAT"));
    } catch (const std::exception& e) {
        error_box(e.what());
        SDL_Quit();
        return 1;
    }

    // For now the logic thread runs the room viewer (development aid).
    const auto base_palette = bifi::data::memgroup_entries(cmbmou).at(0); // DS:19DC, sys_init
    auto logic = [&](bifi::core::Machine& m) { bifi::viewer::run_room_viewer(m, rooms, base_palette, room); };
    bifi::core::Machine machine;
    int rc = 0;
    try {
        if (shot) {
            rc = bifi::platform::save_frame_bmp(bifi::platform::capture_frame(machine, logic), shot) ? 0 : 1;
        } else {
            bifi::platform::run_frontend(machine, logic);
        }
    } catch (const std::exception& e) {
        error_box(e.what());
        rc = 1;
    }
    SDL_Quit();
    return rc;
}
