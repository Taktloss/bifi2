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
#include "platform/display.h"
#include "platform/folder_list.h"
#include "platform/frontend.h"
#include "platform/setup_ui.h"

namespace {

void error_box(const std::string& msg)
{
    std::fprintf(stderr, "bifi2: %s\n", msg.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bi-Fi 2", msg.c_str(), nullptr);
}

void usage()
{
    std::printf("Aufruf: bifi2 [--setup] [--data ORDNER] [--arg TEXT] [--view-room N | --engine | --engine-room N]\n"
                "Ohne Optionen erscheint das Hauptmenü (im Spiel: F12). Mit Optionen startet das\n"
                "Spiel direkt, wie BIFI.BAT: Intro, Menü und Jukebox (XP00), bei Neues\n"
                "Spiel/Fortsetzen die Engine (XP01).\n"
                "  --setup         Hauptmenü mit der Seite Einrichtung öffnen (Datenordner)\n"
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
                "Ohne Angabe wird der zuletzt gewählte Ordner benutzt oder das Hauptmenü gezeigt.\n");
}

// Without a window (--shot). Order: --data, configuration, folder dialog. The original files
// are never copied; only the folder is remembered.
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
    bool setup = false; // --setup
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
        if (!std::strcmp(argv[i], "--setup")) {
            setup = true;
        } else if (!std::strcmp(argv[i], "--data") && i + 1 < argc) {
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

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "bifi2: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    auto cfg = bifi::platform::Config::load();
    const auto user_dir = bifi::platform::Config::file().parent_path();
    cfg.import_psmcfg(user_dir);

    std::vector<std::vector<std::uint8_t>> rooms;
    std::vector<std::uint8_t> cmbmou;
    std::shared_ptr<bifi::data::PakArchive> pak_shared;
    auto load_data = [&](const std::filesystem::path& pak_path) {
        rooms.clear();
        pak_shared = std::make_shared<bifi::data::PakArchive>(bifi::data::PakArchive::open(pak_path));
        const auto& pak = *pak_shared;
        if (auto problem = bifi::data::check_manifest(pak); !problem.empty())
            throw bifi::data::DataError("BIFI.PAK passt nicht zur bekannten Version: " + problem);
        bifi::data::FGroup bfroom(pak.read("RESOURCE/BFROOM.DAT"));
        for (std::size_t i = 0; i < bfroom.size(); ++i)
            rooms.push_back(bfroom.get(i));
        cmbmou = bifi::data::rib_unpack_file(pak.read("RESOURCE/CMBMOU.DAT"));
    };

    // With a window: main menu without options, with --setup, on the first start and whenever
    // the data are missing or do not load (docs/modules/settings.md). Without (--shot): as before.
    std::unique_ptr<bifi::platform::Display> display;
    std::unique_ptr<bifi::platform::SetupUi> ui;
    using bifi::platform::SetupUi;
    bool show_menu = setup || argc == 1;
    SetupUi::Page menu_page = setup ? SetupUi::Page::Setup : SetupUi::Page::Home;
    // Shows the menu if needed and loads the data; false = the user quits.
    auto prepare = [&] {
        while (true) {
            if (show_menu) {
                display->set_in_game(cfg, false);
                const bool play = bifi::platform::run_menu(*display, *ui, menu_page);
                ui->set_error("");
                if (!play)
                    return false;
            }
            try {
                auto pak = bifi::platform::find_pak(cfg.data_dir);
                if (!pak)
                    throw bifi::data::DataError("Im Datenordner liegt keine BIFI.PAK.");
                load_data(*pak);
                display->set_in_game(cfg, true);
                return true;
            } catch (const std::exception& e) {
                ui->set_error(e.what());
                show_menu = true;
                menu_page = SetupUi::Page::Setup;
            }
        }
    };
    if (!shot) {
        std::string error;
        if (data_arg) {
            if (bifi::platform::find_pak(*data_arg)) {
                cfg.data_dir = std::filesystem::absolute(*data_arg);
                cfg.save();
            } else {
                error = "Im angegebenen Ordner wurde keine BIFI.PAK gefunden: " + bifi::platform::path_text(*data_arg);
                show_menu = true;
                menu_page = SetupUi::Page::Setup;
            }
        }
        if (!cfg.setup_done || !bifi::platform::find_pak(cfg.data_dir))
            show_menu = true;
        try {
            display = std::make_unique<bifi::platform::Display>(cfg, "Bi-Fi 2 - Action in Hollywood", !show_menu);
        } catch (const std::exception& e) {
            error_box(e.what());
            SDL_Quit();
            return 1;
        }
        ui = std::make_unique<SetupUi>(*display, cfg, user_dir);
        ui->set_error(error);
        if (!prepare()) {
            ui.reset();
            display.reset();
            SDL_Quit();
            return 0;
        }
    } else {
        auto pak_path = locate_data(data_arg, cfg);
        if (!pak_path) {
            SDL_Quit();
            return 1;
        }
        try {
            load_data(*pak_path);
        } catch (const std::exception& e) {
            error_box(e.what());
            SDL_Quit();
            return 1;
        }
    }

    // --no-sound and --card apply to this run only; otherwise the settings. Set anew for every
    // game started from the menu.
    const int sound_arg = sound, card_arg = card;
    int music = 1, digital = 1;
    auto apply_sound = [&] {
        sound = sound_arg < 0 ? (cfg.sound ? 1 : 0) : sound_arg;
        card = card_arg < 0 && sound ? cfg.card : card_arg;
        music = cfg.music ? 1 : 0;
        digital = cfg.digital ? 1 : 0;
    };
    apply_sound();

    // Logic thread: room viewer (development aid, --view-room), the engine alone (--engine,
    // --engine-room) or by default the game as BIFI.BAT runs it.
    const auto base_palette = bifi::data::memgroup_entries(cmbmou).at(0); // DS:19DC, sys_init
    std::function<void(bifi::core::Machine&)> logic = [&](bifi::core::Machine& m) {
        bifi::viewer::run_room_viewer(m, rooms, base_palette, room);
    };
    auto vfs = std::make_unique<bifi::core::Vfs>(pak_shared, user_dir.empty() ? std::filesystem::path(".") : user_dir);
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
            o.music = music;
            o.digital = digital;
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
            bifi::engine::run_room_dev(m, *vfs, o);
        };
    }
    if (!view_room && engine_room <= 0 && !engine_full) {
        logic = [&](bifi::core::Machine& m) {
            bifi::engine::RunOptions o;
            o.lenient = lenient;
            o.sound = sound != 0;
            o.card = card;
            o.music = music;
            o.digital = digital;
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
            const int level = bifi::engine::run_bifi_bat(m, *vfs, o);
            std::fprintf(stderr, "bifi2: Ende, errorlevel %d\n", level);
        };
    }
    int rc = 0;
    try {
        if (shot) {
            bifi::core::Machine machine(60); // without a window always 60 Hz (tests)
            std::vector<std::int16_t> audio;
            rc = bifi::platform::save_frame_bmp(bifi::platform::capture_frame(machine, logic, shot_frame, wav ? &audio : nullptr), shot) ? 0 : 1;
            if (wav && !bifi::platform::save_wav(audio, bifi::core::OplOut::kRate, wav))
                rc = 1;
        } else {
            // From the menu: back to the menu after the game, until the user quits there or
            // closes the window. Started directly: one game.
            while (true) {
                // Frame rate: fixed (default 60 Hz) or the monitor's with VSync.
                int frame_rate = cfg.frame_rate;
                bool vsync = false;
                if (frame_rate == 0) {
                    const int monitor = display->display_rate();
                    vsync = monitor > 0 && display->set_vsync(true);
                    frame_rate = vsync ? monitor : 60;
                }
                bifi::platform::FrontendOptions fo;
                fo.audio = sound != 0;
                fo.mouse_scale = mouse_scale; // 0 = from the settings (changeable in the game)
                fo.frame_rate = frame_rate;
                fo.vsync = vsync;
                bool window_open;
                {
                    bifi::core::Machine machine(static_cast<unsigned>(frame_rate));
                    window_open = bifi::platform::run_frontend(machine, logic, *display, cfg, *ui, fo);
                }
                if (!show_menu || !window_open)
                    break;
                if (vsync)
                    display->set_vsync(false);
                display->forget_picture();
                menu_page = SetupUi::Page::Home;
                if (!prepare())
                    break;
                apply_sound();
                vfs = std::make_unique<bifi::core::Vfs>(pak_shared, user_dir.empty() ? std::filesystem::path(".") : user_dir);
            }
        }
    } catch (const std::exception& e) {
        error_box(e.what());
        rc = 1;
    }
    ui.reset();
    display.reset();
    SDL_Quit();
    return rc;
}
