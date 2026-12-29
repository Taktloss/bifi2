// Bi-Fi 2 source port – menu operated with injected SDL events: keyboard, mouse and game
// controller, small and wide windows; plus the picture enlargement. No window and no sound
// (dummy drivers), own user folder. Aufruf: bifi_menu_test ORDNER TEIL (TEIL:
// bedienung, maus, bilder BREITExHÖHE ZIELORDNER). With BIFI_DATA (folder with BIFI.PAK) also choosing the data folder.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "platform/config.h"
#include "platform/display.h"
#include "platform/folder_list.h"
#include "platform/setup_ui.h"
#include "platform/upscale.h"

using namespace bifi::platform;
namespace fs = std::filesystem;
using Page = SetupUi::Page;
using Result = SetupUi::Result;

namespace {

int g_failed = 0, g_checked = 0;

void check_at(bool ok, const char* what, int line)
{
    ++g_checked;
    if (!ok) {
        ++g_failed;
        std::printf("FEHLER Zeile %d: %s\n", line, what);
    }
}
#define CHECK(x) check_at((x), #x, __LINE__)

struct Bench {
    Config cfg;
    std::unique_ptr<Display> display;
    std::unique_ptr<SetupUi> ui;
    fs::path shots;
    Result last = Result::None;
    SDL_Texture* tiny = nullptr; // destroyed with the renderer

    Bench(const fs::path& dir, const fs::path& shot_dir) : shots(shot_dir)
    {
        display = std::make_unique<Display>(cfg, "test", false);
        ui = std::make_unique<SetupUi>(*display, cfg, dir);
        tiny = SDL_CreateTexture(display->renderer(), SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, 8, 8);
    }
    void size(int w, int h)
    {
        SDL_SetWindowSize(display->window(), w, h);
        SDL_SyncWindow(display->window());
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
        }
    }
    Result frame()
    {
        // Into a tiny texture: the software renderer needs most of the time for the pixels.
        SDL_SetRenderTarget(display->renderer(), tiny);
        last = ui->frame();
        SDL_SetRenderTarget(display->renderer(), nullptr);
        SDL_FlushRenderer(display->renderer());
        return last;
    }
    void shot(const std::string& name)
    {
        display->draw();
        ui->frame();
        if (!shots.empty())
            if (SDL_Surface* s = SDL_RenderReadPixels(display->renderer(), nullptr)) {
                SDL_SaveBMP(s, path_text(shots / (name + ".bmp")).c_str());
                SDL_DestroySurface(s);
            }
        SDL_RenderPresent(display->renderer());
    }
    Result key(SDL_Scancode sc, bool repeat = false)
    {
        SDL_Event ev{};
        ev.type = SDL_EVENT_KEY_DOWN;
        ev.key.scancode = sc;
        ev.key.key = SDL_GetKeyFromScancode(sc, SDL_KMOD_NONE, false);
        ev.key.down = true;
        ev.key.repeat = repeat;
        const Result r = ui->event(ev);
        ev.type = SDL_EVENT_KEY_UP;
        ev.key.down = false;
        ui->event(ev);
        return r != Result::None ? r : frame();
    }
    Result pad(SDL_GamepadButton b)
    {
        SDL_Event ev{};
        ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        ev.gbutton.button = static_cast<Uint8>(b);
        ui->event(ev);
        ev.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        ui->event(ev);
        return frame();
    }
    void stick(SDL_GamepadAxis a, int v)
    {
        SDL_Event ev{};
        ev.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
        ev.gaxis.axis = static_cast<Uint8>(a);
        ev.gaxis.value = static_cast<Sint16>(v);
        ui->event(ev);
        frame();
    }
    // Position in u of the content box
    SDL_FPoint pos(float x, float y)
    {
        int w = 0, h = 0;
        SDL_GetWindowSize(display->window(), &w, &h);
        const auto fw = static_cast<float>(w), fh = static_cast<float>(h);
        const float u = std::min(fh / 100, fw * 3 / 400), bw = std::min(fw / u, 1600.0f / 9);
        const float px = x < 0 ? bw + x : x; // negative: from the right edge
        return {(fw - bw * u) / 2 + px * u, (fh - 100 * u) / 2 + y * u};
    }
    void move(float x, float y)
    {
        const SDL_FPoint p = pos(x, y);
        SDL_Event ev{};
        ev.type = SDL_EVENT_MOUSE_MOTION;
        ev.motion.x = p.x;
        ev.motion.y = p.y;
        ui->event(ev);
        frame();
    }
    Result button(float x, float y, bool down, Uint8 which = SDL_BUTTON_LEFT)
    {
        const SDL_FPoint p = pos(x, y);
        SDL_Event ev{};
        ev.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        ev.button.button = which;
        ev.button.x = p.x;
        ev.button.y = p.y;
        ui->event(ev);
        return frame();
    }
    Result click(float x, float y)
    {
        const Result r = button(x, y, true);
        if (ui->is_open())
            button(x, y, false);
        return r;
    }
    bool at(Page p, const char* row) { return ui->page() == p && ui->marked_label() == row; }
};

constexpr float kHomeRow = 10.4f, kHomeTop = 47;
float home_y(int row) { return kHomeTop + (static_cast<float>(row) + 0.5f) * kHomeRow; }

void test_home(Bench& b)
{
    b.ui->open(SetupUi::Mode::Launcher);
    b.frame();
    CHECK(b.at(Page::Home, "SPIELDATEN WÄHLEN")); // no data yet
    b.key(SDL_SCANCODE_DOWN);
    CHECK(b.at(Page::Home, "EINSTELLUNGEN"));
    b.key(SDL_SCANCODE_UP);
    b.key(SDL_SCANCODE_UP); // around the corner
    CHECK(b.at(Page::Home, "BEENDEN"));
    CHECK(b.key(SDL_SCANCODE_RETURN) == Result::Quit);
    CHECK(!b.ui->is_open());

    // Before the game "back" never quits, it only marks "Beenden".
    b.ui->open(SetupUi::Mode::Launcher);
    CHECK(b.pad(SDL_GAMEPAD_BUTTON_EAST) == Result::None);
    b.frame();
    CHECK(b.at(Page::Home, "BEENDEN"));

    // Mouse marks and clicks; a resting mouse does not take the mark back.
    b.ui->open(SetupUi::Mode::Launcher);
    b.move(31, home_y(2)); // where the mouse rests when the menu opens
    CHECK(b.at(Page::Home, "SPIELDATEN WÄHLEN"));
    b.move(30, home_y(2));
    CHECK(b.at(Page::Home, "EINRICHTUNG"));
    b.key(SDL_SCANCODE_UP);
    b.frame();
    b.move(30, home_y(2)); // same position again
    CHECK(b.at(Page::Home, "EINSTELLUNGEN"));
    b.click(30, home_y(2));
    b.frame();
    CHECK(b.ui->page() == Page::Setup);
    b.button(30, 50, true, SDL_BUTTON_RIGHT);
    b.frame();
    CHECK(b.ui->page() == Page::Home);

    // Controller: stick moves once until let go, A takes, B goes back.
    b.ui->open(SetupUi::Mode::Launcher);
    b.stick(SDL_GAMEPAD_AXIS_LEFTY, 32000);
    b.stick(SDL_GAMEPAD_AXIS_LEFTY, 30000);
    CHECK(b.at(Page::Home, "EINSTELLUNGEN"));
    b.stick(SDL_GAMEPAD_AXIS_LEFTY, 0);
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.frame();
    CHECK(b.at(Page::Settings, "Vollbild"));
    b.pad(SDL_GAMEPAD_BUTTON_EAST);
    b.frame();
    CHECK(b.at(Page::Home, "EINSTELLUNGEN"));
}

void to_settings(Bench& b, int tab)
{
    b.ui->open(SetupUi::Mode::Launcher, Page::Settings);
    b.frame();
    for (int i = 0; i < 4 && b.ui->marked_label() != "Vollbild"; ++i) {
        b.key(SDL_SCANCODE_E);
        b.frame();
        for (int k = 0; k < 30 && b.ui->marked_label() != "Vollbild"; ++k) // first row again
            if (b.key(SDL_SCANCODE_UP), b.frame(), b.ui->marked_label() == "Soundkarte")
                break;
    }
    for (int i = 0; i < tab; ++i)
        b.pad(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    b.frame();
}

void to_row(Bench& b, const std::string& label)
{
    for (int i = 0; i < 120 && b.ui->marked_label() != label; ++i) {
        b.key(SDL_SCANCODE_DOWN);
        b.frame();
    }
    CHECK(b.ui->marked_label() == label);
}

void test_settings(Bench& b)
{
    // Passing over the rows changes nothing.
    b.cfg = Config();
    to_settings(b, 0);
    for (int tab = 0; tab < 4; ++tab) {
        for (int i = 0; i < 25; ++i)
            b.key(SDL_SCANCODE_DOWN);
        b.key(SDL_SCANCODE_E);
    }
    b.frame();
    const Config d;
    CHECK(b.cfg.fullscreen == d.fullscreen && b.cfg.scale == d.scale && b.cfg.aspect == d.aspect &&
          b.cfg.filter == d.filter && b.cfg.scanlines == d.scanlines && b.cfg.integer_scale == d.integer_scale &&
          b.cfg.frame_rate == d.frame_rate && b.cfg.card == d.card && b.cfg.sound == d.sound && b.cfg.music == d.music &&
          b.cfg.digital == d.digital && b.cfg.mouse_scale == d.mouse_scale && b.cfg.pad == d.pad &&
          b.cfg.pad_speed == d.pad_speed && b.cfg.pad_buttons == d.pad_buttons && b.cfg.keys == d.keys);

    // Every setting by keyboard or controller; the mark stays on its row.
    to_settings(b, 0);
    to_row(b, "Fenstergröße");
    b.key(SDL_SCANCODE_LEFT);
    CHECK(b.cfg.scale == 2);
    b.key(SDL_SCANCODE_RIGHT);
    CHECK(b.cfg.scale == 3);
    to_row(b, "Seitenverhältnis");
    b.pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    CHECK(b.cfg.aspect == 1 && b.ui->marked_label() == "Seitenverhältnis");
    to_row(b, "Darstellung");
    b.key(SDL_SCANCODE_RIGHT);
    CHECK(b.cfg.filter == Config::kSmooth);
    b.key(SDL_SCANCODE_RETURN); // list
    b.frame();
    CHECK(b.at(Page::Pick, "Geglättet"));
    b.key(SDL_SCANCODE_DOWN);
    b.key(SDL_SCANCODE_ESCAPE); // unchanged
    b.frame();
    CHECK(b.at(Page::Settings, "Darstellung") && b.cfg.filter == Config::kSmooth);
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.pad(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.frame();
    CHECK(b.at(Page::Settings, "Darstellung") && b.cfg.filter == Config::kSharp);
    to_row(b, "Röhreneffekt");
    for (int i = 0; i < 25; ++i)
        b.key(SDL_SCANCODE_RIGHT, i > 0);
    CHECK(b.cfg.scanlines == 100);
    b.key(SDL_SCANCODE_LEFT);
    CHECK(b.cfg.scanlines == 95);
    to_row(b, "Nur ganze Vergrößerung");
    b.key(SDL_SCANCODE_SPACE);
    CHECK(b.cfg.integer_scale);
    b.key(SDL_SCANCODE_RIGHT); // already on
    CHECK(b.cfg.integer_scale);
    to_row(b, "Bilder je Sekunde");
    b.key(SDL_SCANCODE_LEFT);
    CHECK(b.cfg.frame_rate == 0);
    to_row(b, "Vollbild");
    b.key(SDL_SCANCODE_RETURN);
    CHECK(b.cfg.fullscreen && !(SDL_GetWindowFlags(b.display->window()) & SDL_WINDOW_FULLSCREEN));
    b.key(SDL_SCANCODE_DOWN); // window size is not available now
    b.frame();
    CHECK(b.ui->marked_label() == "Seitenverhältnis");

    b.cfg = Config();
    to_settings(b, 1);
    CHECK(b.ui->marked_label() == "Soundkarte");
    b.key(SDL_SCANCODE_LEFT);
    CHECK(b.cfg.sound && b.cfg.card == 3);
    for (int i = 0; i < 4; ++i)
        b.key(SDL_SCANCODE_LEFT);
    CHECK(!b.cfg.sound);
    b.key(SDL_SCANCODE_RIGHT);
    CHECK(b.cfg.sound && b.cfg.card == 0);
    to_row(b, "Musik");
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(!b.cfg.music);
    to_row(b, "Sprache und Geräusche");
    b.key(SDL_SCANCODE_LEFT);
    CHECK(!b.cfg.digital);
}

void test_keys(Bench& b)
{
    b.cfg = Config();
    to_settings(b, 2);
    to_row(b, "Taste hinzufügen …");
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.ui->page() == Page::Capture);
    b.pad(SDL_GAMEPAD_BUTTON_EAST); // cancel
    CHECK(b.ui->page() == Page::Settings && b.cfg.keys.empty());
    b.key(SDL_SCANCODE_RETURN);
    b.key(SDL_SCANCODE_K);
    b.frame();
    CHECK(b.at(Page::Pick, "K"));
    b.key(SDL_SCANCODE_ESCAPE); // nothing chosen: no mapping
    b.frame();
    CHECK(b.cfg.keys.empty());
    b.key(SDL_SCANCODE_RETURN);
    b.key(SDL_SCANCODE_K);
    to_row(b, "Esc");
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.cfg.keys.size() == 1 && b.cfg.keys[0].first == "K" && b.cfg.keys[0].second == "Escape");
    to_row(b, "K");
    b.key(SDL_SCANCODE_RETURN);
    to_row(b, "Belegung entfernen");
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.cfg.keys.empty() && b.ui->page() == Page::Settings);

    to_settings(b, 3);
    to_row(b, "X (links)");
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.frame();
    CHECK(b.at(Page::Pick, "nichts"));
    b.pad(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.frame();
    CHECK(b.at(Page::Settings, "X (links)") && b.cfg.pad_buttons["x"] == "mouse_left");
    to_row(b, "Alles zurücksetzen");
    b.key(SDL_SCANCODE_RETURN);
    CHECK(b.cfg.pad_buttons == Config().pad_buttons);
}

// Tabs, arrows and sliders with the mouse in several window sizes.
void test_mouse(Bench& b, int w, int h)
{
    b.cfg = Config();
    to_settings(b, 0);
    b.size(w, h);
    b.frame();
    const float k = std::clamp(3.6f / std::min(static_cast<float>(h) / 100, static_cast<float>(w) * 3 / 400), 1.0f, 1.45f);
    auto row_y = [&](int row) { return 27.5f + (static_cast<float>(row) + 0.5f) * 7 * k; };
    b.click(-11, row_y(1)); // right arrow of the window size
    CHECK(b.cfg.scale == 4);
    b.size(w, h); // the setting has changed the window
    b.frame();
    b.click(20, row_y(3)); // the name opens the list
    b.frame();
    CHECK(b.at(Page::Pick, "Gleichmäßige Pixel"));
    b.click(20, 20.5f + 1.5f * 7 * k);
    b.frame();
    CHECK(b.ui->page() == Page::Settings && b.cfg.filter == Config::kSmooth);
    // Slider: drag beyond the end; the row under the mouse does not matter while dragging.
    const bool scrolls = 7 * 7 * k > 51.5f;
    const float end = scrolls ? -12.4f : -10.0f;
    b.button(end - 17, row_y(4), true);
    CHECK(b.cfg.scanlines == 50);
    b.move(end + 8, row_y(2));
    CHECK(b.cfg.scanlines == 100);
    b.move(end - 60, row_y(4));
    CHECK(b.cfg.scanlines == 0);
    b.button(end - 60, row_y(4), false);
    b.move(end, row_y(4));
    CHECK(b.cfg.scanlines == 0);
    b.click(20, 20.5f); // second tab
    b.frame();
    b.move(30, row_y(0));
    CHECK(b.at(Page::Settings, "Soundkarte"));
}

void test_in_game(Bench& b)
{
    b.cfg = Config();
    b.ui->open(SetupUi::Mode::InGame);
    b.frame();
    CHECK(b.at(Page::Home, "WEITERSPIELEN"));
    CHECK(b.key(SDL_SCANCODE_ESCAPE) == Result::Resume && !b.ui->is_open());
    b.ui->open(SetupUi::Mode::InGame);
    b.key(SDL_SCANCODE_DOWN);
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.ui->page() == Page::Settings);
    CHECK(b.key(SDL_SCANCODE_F12) == Result::Resume && !b.ui->is_open());
    b.ui->open(SetupUi::Mode::InGame);
    b.pad(SDL_GAMEPAD_BUTTON_DPAD_UP);
    CHECK(b.pad(SDL_GAMEPAD_BUTTON_SOUTH) == Result::None); // asks first
    b.frame();
    CHECK(b.at(Page::Leave, "Weiterspielen"));
    b.pad(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    CHECK(b.pad(SDL_GAMEPAD_BUTTON_SOUTH) == Result::Quit);
}

void test_folders(Bench& b, const fs::path& dir, const char* data)
{
    const fs::path root = dir / "ordner";
    fs::create_directories(root / "Ä-Spiele" / "Leer");
    fs::create_directories(root / ".versteckt");
    std::vector<fs::path> list;
    CHECK(list_folders(root, list) && list.size() == 1);
    CHECK(!list_folders(root / "gibt es nicht", list) && list.empty());

    b.cfg = Config();
    b.ui->open(SetupUi::Mode::Launcher);
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.ui->page() == Page::Folders);
    b.key(SDL_SCANCODE_ESCAPE);
    b.frame();
    CHECK(b.ui->page() == Page::Home);
    b.ui->show_folder(root);
    b.frame();
    CHECK(b.at(Page::Folders, "Diesen Ordner nehmen"));
    to_row(b, "Ä-Spiele");
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH);
    b.frame();
    CHECK(b.at(Page::Folders, "Diesen Ordner nehmen"));
    b.pad(SDL_GAMEPAD_BUTTON_SOUTH); // no BIFI.PAK here: stays, keeps the old setting
    b.frame();
    CHECK(b.ui->page() == Page::Folders && b.cfg.data_dir.empty());
    b.shot("ordner-fehler");
    b.pad(SDL_GAMEPAD_BUTTON_EAST); // exactly one step back, on the same row
    b.frame();
    CHECK(b.at(Page::Folders, "Ä-Spiele"));
    // A broken file is not accepted.
    std::ofstream(root / "Ä-Spiele" / "bifi.pak") << "kaputt";
    b.ui->show_folder(root / "Ä-Spiele");
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.ui->page() == Page::Folders && b.cfg.data_dir.empty());
    fs::remove(root / "Ä-Spiele" / "bifi.pak");
    if (!data)
        return;
    b.ui->open(SetupUi::Mode::Launcher);
    b.ui->show_folder(fs::path(reinterpret_cast<const char8_t*>(data)));
    b.key(SDL_SCANCODE_RETURN);
    b.frame();
    CHECK(b.at(Page::Home, "SPIELEN") && !b.cfg.data_dir.empty());
    CHECK(b.key(SDL_SCANCODE_RETURN) == Result::Play && b.cfg.setup_done);
}

void test_config()
{
    fs::create_directories(Config::file().parent_path());
    std::ofstream(Config::file()) << "filter = 0\nscanlines = 30\n"; // before the main menu
    CHECK(Config::load().filter == Config::kEven && Config::load().scanlines == 30);
    std::ofstream(Config::file()) << "filter = 1\n";
    CHECK(Config::load().filter == Config::kSoft);
    Config c;
    c.filter = Config::kSharp; // chosen again: stays
    CHECK(c.save() && Config::load().filter == Config::kSharp);
    c.filter = Config::kSmooth;
    CHECK(c.save() && Config::load().filter == Config::kSmooth);
    fs::remove(Config::file());
    CHECK(Config::load().filter == Config::kEven);
}

void test_smoother()
{
    std::array<std::uint32_t, 256> palette{};
    palette[1] = 0xFFFFFF;
    palette[2] = 0x123456;
    Smoother s;
    std::vector<std::uint8_t> flat(64, 2);
    const auto& same = s.run(flat, 8, 8, palette);
    CHECK(same.size() == 1024 && std::all_of(same.begin(), same.end(), [](std::uint32_t v) { return v == 0x123456; }));
    // Straight edges stay sharp, a staircase becomes a line, turned pictures give turned results.
    std::vector<std::uint8_t> half(64), stairs(64), turned(64);
    for (std::size_t y = 0; y < 8; ++y)
        for (std::size_t x = 0; x < 8; ++x) {
            half[y * 8 + x] = x >= 4;
            stairs[y * 8 + x] = x > y;
            turned[x * 8 + 7 - y] = x > y; // quarter turn of stairs
        }
    const auto& straight = s.run(half, 8, 8, palette);
    bool ok = true;
    for (std::size_t i = 0; i < straight.size(); ++i)
        ok = ok && straight[i] == (i % 32 >= 16 ? 0xFFFFFFu : 0u);
    CHECK(ok);
    const std::vector<std::uint32_t> a = s.run(stairs, 8, 8, palette);
    const std::vector<std::uint32_t> t = s.run(turned, 8, 8, palette);
    CHECK(std::any_of(a.begin(), a.end(), [](std::uint32_t v) { return v != 0 && v != 0xFFFFFF; }));
    ok = true;
    for (std::size_t y = 0; y < 32; ++y)
        for (std::size_t x = 0; x < 32; ++x)
            ok = ok && a[y * 32 + x] == t[x * 32 + 31 - y];
    CHECK(ok);
}

// Every page in one window shape, to look at.
void pictures(Bench& b, const char* data, const std::string& size)
{
    int w = 0, h = 0;
    if (std::sscanf(size.c_str(), "%dx%d", &w, &h) != 2)
        return;
    const std::string tag = size + "-";
    if (data)
        b.cfg.data_dir = fs::path(reinterpret_cast<const char8_t*>(data));
    b.cfg.keys = {{"K", "Escape"}};
    b.size(w, h);
    to_settings(b, 0);
    to_row(b, "Darstellung");
    for (const char* name : {"bild", "ton", "tasten", "gamepad"}) {
        b.shot(tag + name);
        b.pad(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        b.frame();
    }
    b.ui->open(SetupUi::Mode::Launcher);
    b.shot(tag + "start");
    b.ui->open(SetupUi::Mode::Launcher, Page::Setup);
    b.shot(tag + "einrichtung");
    b.ui->show_folder({});
    b.shot(tag + "orte");
    b.ui->open(SetupUi::Mode::InGame);
    b.shot(tag + "f12");
    b.key(SDL_SCANCODE_UP);
    b.key(SDL_SCANCODE_RETURN);
    b.shot(tag + "beenden");
}

} // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 2 ? argv[2] : "";
    if (part != "bedienung" && part != "maus" && !(part == "bilder" && argc > 4)) {
        std::printf("Aufruf: bifi_menu_test ORDNER bedienung|maus|bilder [BREITExHÖHE ZIELORDNER]\n");
        return 2;
    }
    const fs::path dir = fs::absolute(argv[1]);
    fs::create_directories(dir);
    SDL_setenv_unsafe("XDG_DATA_HOME", path_text(dir).c_str(), 1); // never the user's own settings
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
        std::printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (Config::file().string().rfind(dir.string(), 0) != 0) {
        std::printf("Benutzerordner nicht umgelenkt, Test abgebrochen\n");
        return 1;
    }
    const char* data = std::getenv("BIFI_DATA");
    {
        Bench b(dir, part == "bilder" ? fs::absolute(argv[4]) : fs::path());
        if (part == "bilder") {
            pictures(b, data, argv[3]);
        } else if (part == "maus") {
            test_mouse(b, 854, 480);
            test_mouse(b, 3440, 1440); // 21:9
            test_mouse(b, 640, 480);
        } else {
            test_config();
            test_smoother();
            test_home(b);
            test_settings(b);
            test_keys(b);
            test_in_game(b);
            test_folders(b, dir, data);
        }
    }
    SDL_Quit();
    std::printf("Menü: %d Prüfungen, %d Fehler\n", g_checked, g_failed);
    return g_failed ? 1 : 0;
}
