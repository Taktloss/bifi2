// Bi-Fi 2 source port – program entry: locate the original data, open the window.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <memory>
#include <optional>
#include <string>

#include "core/machine.h"
#include "data/manifest.h"
#include "data/pak.h"
#include "data/rib.h"
#include "core/vfs.h"
#include "engine/runner.h"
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
    std::printf("Aufruf: bifi2 [--data ORDNER] [--arg TEXT] [--view-room N | --engine | --engine-room N]\n"
                "Ohne --view-room/--engine/--engine-room startet das Spiel wie BIFI.BAT: Intro,\n"
                "Menü und Jukebox (XP00), bei Neues Spiel/Fortsetzen die Engine (XP01).\n"
                "  --data ORDNER   Ordner mit den Original-Installationsdateien (BIFI.PAK)\n"
                "  --view-room N   Raumbetrachter (Entwicklung): Eintrag N aus BFROOM.DAT,\n"
                "                  Pfeiltasten links/rechts blättern\n"
                "  --engine        portierte Engine ab xp01_main (Optionsmenü, dann Spielstand)\n"

                "  --arg TEXT      Argument für das Spiel wie bei BIFI.BAT (z. B. /JUKEBOX),\n"
                "                  mehrfach möglich\n"
                "  --engine-room N portierte Engine (Entwicklung): Raum N betreten und spielen,\n"
                "                  endet beim Raumwechsel oder an nicht portierten Stellen\n"
                "  --entry ID      mit --engine-room: Eingang (Ausgangskennung, z. B. 0x6E;\n"
                "                  Standard: erster Ausgang des Raums)\n"
                "  --input DATEI   mit --engine-room: Eingabeskript (Zeit in s, move/down/up/key)\n"
                "  --lenient       mit --engine-room: nicht portierte Aufrufe melden und\n"
                "                  überspringen statt abzubrechen (weicht vom Original ab)\n"
                "  --no-sound      ohne Soundkarte (wie im Original ohne Karte) und ohne Tonausgabe\n"
                "  --card N        Soundkarte für diesen Lauf (sonst aus PSMCFG4.DAT): 0 SB 1.x,\n"
                "                  1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo, 5 SB-kompatibel\n"
                "  --mouse-scale F Faktor für die Mausbewegung (sonst aus den Einstellungen, 1 = wie DOSBox-X)\n"
                "  --shot DATEI    Bild als BMP speichern und beenden\n"
                "  --frame N       mit --shot: Bild Nummer N (ab 0) statt des ersten\n"
                "  --frame end     mit --shot: bis das Spiel selbst endet, letztes Bild\n"
                "  --wav DATEI     mit --shot: FM-Ausgabe bis dahin als WAV speichern\n"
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
    int engine_room = 0;
    bool engine_full = false; // --engine: XP01 from xp01_main (options menu first)
    bool view_room = false;   // --view-room: room viewer instead of the game
    std::vector<std::string> game_args; // --arg: command line of the game (BIFI.BAT %1…%5)
    int engine_entry = bifi::engine::kEntryDefault;
    double mouse_scale = 0; // --mouse-scale; 0 = from the configuration
    bool lenient = false;
    int sound = -1; // --no-sound: 0; −1 = from the configuration
    int card = -1; // --card: sound card type for this run (PSMCFG4.DAT +22h)
    const char* input_script = nullptr;
    const char* shot = nullptr;
    const char* wav = nullptr;
    unsigned shot_frame = 0;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--data") && i + 1 < argc) {
            data_arg = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[++i]));
        } else if (!std::strcmp(argv[i], "--wav") && i + 1 < argc) {
            wav = argv[++i];
        } else if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) {
            shot = argv[++i];
        } else if (!std::strcmp(argv[i], "--mouse-scale") && i + 1 < argc) {
            mouse_scale = std::atof(argv[++i]);
        } else if (!std::strcmp(argv[i], "--entry") && i + 1 < argc) {
            engine_entry = static_cast<int>(std::strtol(argv[++i], nullptr, 0));
        } else if (!std::strcmp(argv[i], "--input") && i + 1 < argc) {
            input_script = argv[++i];
        } else if (!std::strcmp(argv[i], "--lenient")) {
            lenient = true;
        } else if (!std::strcmp(argv[i], "--no-sound")) {
            sound = 0;
        } else if (!std::strcmp(argv[i], "--card") && i + 1 < argc) {
            char* end = nullptr;
            card = static_cast<int>(std::strtol(argv[++i], &end, 10));
            if (*end || card < 0 || card > 5) {
                usage();
                return 2;
            }
        } else if (!std::strcmp(argv[i], "--frame") && i + 1 < argc) {
            ++i;
            shot_frame = !std::strcmp(argv[i], "end") ? bifi::platform::kFrameEnd
                                                      : static_cast<unsigned>(std::atoi(argv[i]));
        } else if (!std::strcmp(argv[i], "--view-room") && i + 1 < argc) {
            room = std::atoi(argv[++i]);
            view_room = true;
        } else if (!std::strcmp(argv[i], "--engine")) {
            engine_room = 0;
            engine_full = true;
        } else if (!std::strcmp(argv[i], "--xp00")) {
            // former switch for the BIFI.BAT flow, now the default
        } else if (!std::strcmp(argv[i], "--arg") && i + 1 < argc) {
            game_args.emplace_back(argv[++i]);
        } else if (!std::strcmp(argv[i], "--engine-room") && i + 1 < argc) {
            engine_room = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            usage();
            return 0;
        } else {
            usage();
            return 2;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "bifi2: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    auto cfg = bifi::platform::Config::load();
    if (sound < 0)
        sound = cfg.sound ? 1 : 0;
    auto pak_path = locate_data(data_arg, cfg);
    if (!pak_path) {
        SDL_Quit();
        return 1;
    }

    std::vector<std::vector<std::uint8_t>> rooms;
    std::vector<std::uint8_t> cmbmou;
    std::shared_ptr<bifi::data::PakArchive> pak_shared;
    try {
        pak_shared = std::make_shared<bifi::data::PakArchive>(bifi::data::PakArchive::open(*pak_path));
        const auto& pak = *pak_shared;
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

    // Logic thread: room viewer (development aid, --view-room), the engine alone (--engine,
    // --engine-room) or by default the game as BIFI.BAT runs it.
    const auto base_palette = bifi::data::memgroup_entries(cmbmou).at(0); // DS:19DC, sys_init
    std::function<void(bifi::core::Machine&)> logic = [&](bifi::core::Machine& m) {
        bifi::viewer::run_room_viewer(m, rooms, base_palette, room);
    };
    const auto user_dir = bifi::platform::Config::file().parent_path();
    bifi::core::Vfs vfs(pak_shared, user_dir.empty() ? std::filesystem::path(".") : user_dir);
    std::vector<bifi::engine::ScriptedInput> script;
    if (input_script) {
        std::ifstream f(input_script);
        std::stringstream ss;
        ss << f.rdbuf();
        try {
            script = bifi::engine::parse_input_script(ss.str());
        } catch (const std::exception& e) {
            error_box(e.what());
            SDL_Quit();
            return 2;
        }
    }
    if (engine_room > 0 || engine_full) {
        logic = [&](bifi::core::Machine& m) {
            bifi::engine::RunOptions o;
            o.room = engine_room;
            o.entry = engine_entry;
            o.lenient = lenient;
            o.sound = sound != 0;
            o.card = card;
            o.script = script;
            o.args = game_args;
            o.on_unported = [](const std::string& fn) {
                std::fprintf(stderr, "bifi2: nicht portiert, übersprungen: XP01 %s\n", fn.c_str());
            };
            o.on_room = [](int r) { std::fprintf(stderr, "bifi2: Raum %d\n", r); };
            o.on_shot = [](const bifi::core::Frame& f, const std::string& path) {
                if (!bifi::platform::save_frame_bmp(f, path.c_str()))
                    std::fprintf(stderr, "bifi2: Bild %s nicht gespeichert\n", path.c_str());
            };
            bifi::engine::run_room_dev(m, vfs, o);
        };
    }
    if (!view_room && engine_room <= 0 && !engine_full) {
        logic = [&](bifi::core::Machine& m) {
            bifi::engine::RunOptions o;
            o.lenient = lenient;
            o.sound = sound != 0;
            o.card = card;
            o.script = script;
            o.args = game_args;
            o.on_unported = [](const std::string& fn) {
                std::fprintf(stderr, "bifi2: nicht portiert, übersprungen: XP01 %s\n", fn.c_str());
            };
            o.on_room = [](int r) { std::fprintf(stderr, "bifi2: Raum %d\n", r); };
            o.on_shot = [](const bifi::core::Frame& f, const std::string& path) {
                if (!bifi::platform::save_frame_bmp(f, path.c_str()))
                    std::fprintf(stderr, "bifi2: Bild %s nicht gespeichert\n", path.c_str());
            };
            const int level = bifi::engine::run_bifi_bat(m, vfs, o);
            std::fprintf(stderr, "bifi2: Ende, errorlevel %d\n", level);
        };
    }
    bifi::core::Machine machine;
    int rc = 0;
    try {
        if (shot) {
            std::vector<std::int16_t> audio;
            rc = bifi::platform::save_frame_bmp(bifi::platform::capture_frame(machine, logic, shot_frame, wav ? &audio : nullptr), shot) ? 0 : 1;
            if (wav && !bifi::platform::save_wav(audio, bifi::core::OplOut::kRate, wav))
                rc = 1;
        } else {
            bifi::platform::FrontendOptions fo;
            fo.audio = sound != 0;
            fo.mouse_scale = mouse_scale > 0 ? mouse_scale : cfg.mouse_scale;
            fo.scale = cfg.scale;
            fo.fullscreen = cfg.fullscreen;
            fo.config = &cfg;
            fo.user_dir = user_dir;
            bifi::platform::run_frontend(machine, logic, fo);
        }
    } catch (const std::exception& e) {
        error_box(e.what());
        rc = 1;
    }
    SDL_Quit();
    return rc;
}
