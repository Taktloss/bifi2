// Bi-Fi 2 source port – main menu, settings and setup (not original). Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/setup_ui.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iterator>
#include <utility>

#include "data/manifest.h"
#include "data/pak.h"
#include "platform/config.h"
#include "platform/datapath.h"
#include "platform/display.h"
#include "platform/folder_list.h"
#include "platform/input_map.h"

namespace bifi::platform {

namespace {

const std::vector<std::string> kCards = {"Keine", "SB 1.x", "SB 2.0", "SB Pro", "SB 16 mono", "SB 16 stereo",
                                         "SB-kompatibel"};
const std::vector<std::string> kAspects = {"4:3 wie am Röhrenmonitor", "Quadratische Pixel"};
// Order in the menu; cfg.filter keeps its numbers.
constexpr int kFilterOrder[] = {Config::kEven, Config::kSmooth, Config::kSharp, Config::kSoft};
const std::vector<std::string> kFilterNames = {"Gleichmäßige Pixel", "Geglättet", "Scharf", "Weich"};

constexpr Uint64 kCaptureMs = 8000;

int wrap(int v, int n) { return (v % n + n) % n; }

std::string percent(int v) { return v ? std::to_string(v) + " %" : "Aus"; }

std::string factor(double v)
{
    char s[32];
    std::snprintf(s, sizeof s, "%.2f", v);
    for (char& c : s)
        if (c == '.')
            c = ',';
    return std::string(s) + "×";
}

MenuRow text_row(std::string text, MenuRow::Tone tone = MenuRow::Normal)
{
    MenuRow r;
    r.kind = MenuRow::Text;
    r.label = std::move(text);
    r.tone = tone;
    return r;
}

MenuRow action_row(std::string label, std::string value, std::string help, std::function<void()> accept)
{
    MenuRow r;
    r.label = std::move(label);
    r.value = std::move(value);
    r.help = std::move(help);
    r.accept = std::move(accept);
    return r;
}

MenuRow entry_row(std::string label, std::function<void()> accept)
{
    MenuRow r = action_row(std::move(label), "", "", std::move(accept));
    r.kind = MenuRow::Entry;
    return r;
}

MenuRow toggle_row(std::string label, bool value, std::string help, std::function<void(bool)> set)
{
    MenuRow r = action_row(std::move(label), value ? "An" : "Aus", std::move(help), [set, value] { set(!value); });
    r.kind = MenuRow::Toggle;
    r.accept_hint = "Umschalten";
    // left = off, right = on
    r.step = [set, value](int dir) {
        if (value != (dir > 0))
            set(dir > 0);
    };
    return r;
}

MenuRow slider_row(std::string label, std::string value, double v, double lo, double hi, double step,
                   std::string help, std::function<void(double)> set)
{
    MenuRow r;
    r.kind = MenuRow::Slider;
    r.label = std::move(label);
    r.value = std::move(value);
    r.help = std::move(help);
    r.fraction = static_cast<float>((v - lo) / (hi - lo));
    auto snapped = [set, lo, hi, step](double x) { set(std::clamp(std::round(x / step) * step, lo, hi)); };
    r.step = [snapped, v, step](int dir) { snapped(v + dir * step); };
    r.slide = [snapped, lo, hi](float f) { snapped(lo + (hi - lo) * static_cast<double>(f)); };
    return r;
}

} // namespace

SetupUi::SetupUi(Display& display, Config& cfg, std::filesystem::path user_dir)
    : display_(display), cfg_(cfg), user_dir_(std::move(user_dir))
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui_ImplSDL3_InitForSDLRenderer(display_.window(), display_.renderer());
    ImGui_ImplSDLRenderer3_Init(display_.renderer());
    menu_.open_pad();
    check_data();
}

SetupUi::~SetupUi()
{
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void SetupUi::open(Mode mode, Page page)
{
    mode_ = mode;
    open_ = true;
    page_ = page;
    result_ = Result::None;
    opened_at_ = SDL_GetTicks();
    menu_.reset();
    menu_.mark("home", 0);
    menu_.mark("home-game", 0);
    check_data();
}

void SetupUi::close()
{
    open_ = false;
    menu_.reset();
    cfg_.export_psmcfg(user_dir_);
    cfg_.save();
}

void SetupUi::changed(bool resize)
{
    display_.apply(cfg_, resize);
    ++generation_;
}

bool SetupUi::probe(const std::filesystem::path& dir, std::string& why)
{
    const auto pak = find_pak(dir);
    if (!pak) {
        why = "In diesem Ordner liegt keine BIFI.PAK.";
        return false;
    }
    try {
        const auto archive = data::PakArchive::open(*pak);
        if (auto problem = data::check_manifest(archive); !problem.empty()) {
            why = "BIFI.PAK passt nicht zur bekannten Fassung: " + problem;
            return false;
        }
    } catch (const std::exception& e) {
        why = std::string("BIFI.PAK ist nicht lesbar: ") + e.what();
        return false;
    }
    why.clear();
    return true;
}

void SetupUi::check_data()
{
    if (cfg_.data_dir.empty()) {
        data_ok_ = false;
        data_status_ = "Noch kein Ordner gewählt.";
        return;
    }
    data_ok_ = probe(cfg_.data_dir, data_status_);
    if (data_ok_)
        data_status_ = "BIFI.PAK gefunden, deutsche Fassung von 1994 erkannt.";
}

SetupUi::Result SetupUi::event(const SDL_Event& ev)
{
    const bool key = ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat;
    if (page_ == Page::Capture && ev.type == SDL_EVENT_KEY_DOWN) {
        if (!key || ev.key.scancode == SDL_SCANCODE_UNKNOWN)
            return Result::None;
        go(Page::Settings);
        if (ev.key.scancode == SDL_SCANCODE_F12)
            return Result::None; // always opens the settings, cannot be mapped
        // The key only gets a mapping once its effect is chosen.
        const std::string from = SDL_GetScancodeName(ev.key.scancode);
        const auto old = std::find_if(cfg_.keys.begin(), cfg_.keys.end(), [&](const auto& k) { return k.first == from; });
        const SDL_Scancode now = old == cfg_.keys.end() ? ev.key.scancode : SDL_GetScancodeFromName(old->second.c_str());
        std::vector<Option> options;
        int current = 0;
        for (SDL_Scancode sc : game_keys()) {
            if (sc == now)
                current = static_cast<int>(options.size());
            options.push_back({key_label(sc), [this, from, sc] {
                                   const std::string to = SDL_GetScancodeName(sc);
                                   const auto it = std::find_if(cfg_.keys.begin(), cfg_.keys.end(),
                                                                [&](const auto& k) { return k.first == from; });
                                   if (it == cfg_.keys.end())
                                       cfg_.keys.emplace_back(from, to);
                                   else
                                       it->second = to;
                                   changed();
                               }});
        }
        pick(key_label(ev.key.scancode) + " wirkt als", std::move(options), current);
        return Result::None;
    }
    if (mode_ == Mode::InGame && key && ev.key.scancode == SDL_SCANCODE_F12) {
        close();
        return Result::Resume;
    }
    ImGui_ImplSDL3_ProcessEvent(&ev);
    menu_.event(ev);
    return Result::None;
}

SetupUi::Result SetupUi::frame()
{
    if (page_ == Page::Capture && SDL_GetTicks() >= capture_until_)
        go(Page::Settings);
    int w = 0, h = 0;
    SDL_GetWindowSize(display_.window(), &w, &h);
    look::Frame f = look::begin_frame(static_cast<float>(std::max(w, 1)), static_cast<float>(std::max(h, 1)));
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    f.dl = ImGui::GetBackgroundDrawList();
    const double seconds = static_cast<double>(SDL_GetTicks() - opened_at_) / 1000.0;
    if (menu_.frame(f, build(), seconds))
        go_back();
    ImGui::Render();
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), display_.renderer());
    const Result r = std::exchange(result_, Result::None);
    if (r != Result::None)
        close();
    return r;
}

void SetupUi::go_back()
{
    switch (page_) {
    case Page::Home:
        if (mode_ == Mode::InGame)
            result_ = Result::Resume;
        else
            menu_.mark("home", 3); // nothing to go back to: mark "Beenden"
        break;
    case Page::Pick:
    case Page::Capture: go(Page::Settings); break;
    case Page::Folders:
        if (trail_.empty()) {
            go(folders_from_);
        } else {
            trail_.pop_back();
            read_folder();
        }
        break;
    case Page::Settings:
    case Page::Setup:
    case Page::Leave: go(Page::Home); break;
    }
}

void SetupUi::pick(std::string title, std::vector<Option> options, int current)
{
    pick_title_ = std::move(title);
    pick_options_ = std::move(options);
    pick_current_ = current;
    menu_.mark("pick", current);
    go(Page::Pick);
}

void SetupUi::start_capture()
{
    capture_until_ = SDL_GetTicks() + kCaptureMs;
    go(Page::Capture);
}

MenuPage SetupUi::build()
{
    MenuPage p;
    p.over_game = mode_ == Mode::InGame;
    if (p.over_game)
        p.status = "Spiel angehalten";
    switch (page_) {
    case Page::Home: build_home(p); break;
    case Page::Settings: build_settings(p); break;
    case Page::Setup: build_setup(p); break;
    case Page::Folders: build_folders(p); break;
    case Page::Pick:
        p.id = "pick";
        p.title = pick_title_;
        for (std::size_t i = 0; i < pick_options_.size(); ++i)
            p.rows.push_back(action_row(pick_options_[i].label, static_cast<int>(i) == pick_current_ ? "gewählt" : "", "",
                                        [this, take = pick_options_[i].take] {
                                            go(Page::Settings);
                                            take();
                                        }));
        break;
    case Page::Capture: {
        p.id = "capture";
        p.title = "TASTE BELEGEN";
        const Uint64 now = SDL_GetTicks();
        const Uint64 left = capture_until_ > now ? (capture_until_ - now + 999) / 1000 : 0;
        p.rows.push_back(text_row("Drücke jetzt die Taste, die du belegen willst. Danach wählst du, als welche Taste sie wirken soll."));
        p.rows.push_back(text_row("Ohne Eingabe bleibt in " + std::to_string(left) + " Sekunden alles, wie es war."));
        p.rows.push_back(action_row("Abbrechen", "", "", [this] { go(Page::Settings); }));
        break;
    }
    case Page::Leave:
        p.id = "leave";
        p.title = "SPIEL BEENDEN?";
        p.rows.push_back(text_row("Was du seit dem letzten Speichern gespielt hast, geht verloren."));
        p.rows.push_back(action_row("Weiterspielen", "", "", [this] { result_ = Result::Resume; }));
        p.rows.push_back(action_row("Spiel beenden", "", "", [this] { result_ = Result::Quit; }));
        break;
    }
    return p;
}

void SetupUi::build_home(MenuPage& p)
{
    const bool game = mode_ == Mode::InGame;
    p.id = game ? "home-game" : "home";
    p.can_go_back = game;
    if (game) {
        p.rows.push_back(entry_row("WEITERSPIELEN", [this] { result_ = Result::Resume; }));
    } else if (data_ok_) {
        p.status = "Spieldaten gefunden";
        p.rows.push_back(entry_row("SPIELEN", [this] {
            cfg_.setup_done = true;
            result_ = Result::Play;
        }));
    } else {
        p.status = "Du brauchst die Datei BIFI.PAK vom Original-Datenträger.";
        p.rows.push_back(entry_row("SPIELDATEN WÄHLEN", [this] { show_folder({}); }));
    }
    p.rows.push_back(entry_row("EINSTELLUNGEN", [this] { go(Page::Settings); }));
    p.rows.push_back(entry_row("EINRICHTUNG", [this] { go(Page::Setup); }));
    if (game)
        p.rows.push_back(entry_row("SPIEL BEENDEN", [this] {
            menu_.mark("leave", 1);
            go(Page::Leave);
        }));
    else
        p.rows.push_back(entry_row("BEENDEN", [this] { result_ = Result::Quit; }));
}

void SetupUi::build_settings(MenuPage& p)
{
    p.title = "EINSTELLUNGEN";
    p.tabs = {"BILD", "TON", "MAUS & TASTEN", "GAMEPAD"};
    p.tab = tab_;
    p.id = "settings" + std::to_string(tab_);
    p.on_tab = [this](int t) { tab_ = t; };
    switch (tab_) {
    case 0: rows_picture(p.rows); break;
    case 1: rows_sound(p.rows); break;
    case 2: rows_input(p.rows); break;
    default: rows_pad(p.rows); break;
    }
}

void SetupUi::rows_picture(std::vector<MenuRow>& rows)
{
    // A choice from a fixed list: left/right steps, "take" opens the list.
    auto choice = [this](std::string label, const std::vector<std::string>& names, int current, std::string help,
                         std::function<void(int)> set) {
        MenuRow r;
        r.kind = MenuRow::Choice;
        r.label = label;
        const int n = static_cast<int>(names.size());
        r.value = names[static_cast<std::size_t>(std::clamp(current, 0, n - 1))];
        r.help = std::move(help);
        r.accept_hint = "Auswählen";
        r.step = [set, current, n](int dir) { set(wrap(current + dir, n)); };
        r.accept = [this, label, names, current, set] {
            std::vector<Option> options;
            for (std::size_t i = 0; i < names.size(); ++i)
                options.push_back({names[i], [set, i] { set(static_cast<int>(i)); }});
            pick(label, std::move(options), current);
        };
        return r;
    };

    rows.push_back(toggle_row("Vollbild", cfg_.fullscreen,
                              mode_ == Mode::InGame ? "Das Spiel füllt den ganzen Bildschirm."
                                                    : "Das Spiel füllt den ganzen Bildschirm, das Hauptmenü bleibt im Fenster.",
                              [this](bool v) {
                                  cfg_.fullscreen = v;
                                  changed(true);
                              }));
    std::vector<std::string> sizes;
    for (int i = 1; i <= 6; ++i)
        sizes.push_back(std::to_string(320 * i) + " × " + std::to_string(240 * i));
    rows.push_back(choice("Fenstergröße", sizes, cfg_.scale - 1, "Gilt, solange Vollbild aus ist.", [this](int i) {
        cfg_.scale = i + 1;
        changed(true);
    }));
    rows.back().enabled = !cfg_.fullscreen;
    rows.push_back(choice("Seitenverhältnis", kAspects, cfg_.aspect,
                          "Das Original lief auf 4:3-Monitoren. Mit quadratischen Pixeln wirkt das Bild flacher.", [this](int i) {
                              cfg_.aspect = i;
                              changed();
                          }));
    static const char* const kFilterHelp[] = {
        "Alle Pixel sind gleich groß, in jeder Fenstergröße. Sieht aus wie das Original.",
        "Runde Kanten statt Treppen. Schrift und Figuren wirken weicher.",
        "Harte Pixel. In manchen Fenstergrößen sind sie unterschiedlich hoch.",
        "Das ganze Bild ist weichgezeichnet."};
    const int filter = static_cast<int>(std::find(std::begin(kFilterOrder), std::end(kFilterOrder), cfg_.filter) - std::begin(kFilterOrder));
    rows.push_back(choice("Darstellung", kFilterNames, filter, kFilterHelp[std::clamp(filter, 0, 3)], [this](int i) {
        cfg_.filter = kFilterOrder[i];
        changed();
    }));
    rows.push_back(slider_row("Röhreneffekt", percent(cfg_.scanlines), cfg_.scanlines, 0, 100, 5,
                              "Dunkle Zeilen, feine Farbstreifen und leichtes Leuchten wie auf einem alten Monitor.", [this](double v) {
                                  cfg_.scanlines = static_cast<int>(std::lround(v));
                                  changed();
                              }));
    rows.push_back(toggle_row("Nur ganze Vergrößerung", cfg_.integer_scale,
                              "Vergrößert nur um 2, 3, 4 … Der Rest bleibt schwarz.", [this](bool v) {
                                  cfg_.integer_scale = v;
                                  changed();
                              }));
    std::vector<int> rates(std::begin(Config::kFrameRates), std::end(Config::kFrameRates));
    rates.push_back(0);
    std::vector<std::string> names;
    int current = 0;
    for (std::size_t i = 0; i < rates.size(); ++i) {
        if (rates[i] == cfg_.frame_rate)
            current = static_cast<int>(i);
        const int monitor = display_.display_rate();
        names.push_back(rates[i]       ? std::to_string(rates[i])
                        : monitor > 0 ? "Wie der Monitor (" + std::to_string(monitor) + ")"
                                      : "Wie der Monitor");
    }
    std::string help = "Mehr Bilder zeigen Bewegungen flüssiger. Das Spiel wird dadurch nicht schneller.";
    if (mode_ == Mode::InGame)
        help += " Wirkt, wenn du das nächste Mal auf „Spielen“ gehst.";
    rows.push_back(choice("Bilder je Sekunde", names, current, help, [this, rates](int i) {
        cfg_.frame_rate = rates[static_cast<std::size_t>(i)];
        changed();
    }));
}

void SetupUi::rows_sound(std::vector<MenuRow>& rows)
{
    const std::string later = mode_ == Mode::InGame ? " Wirkt, wenn du das nächste Mal auf „Spielen“ gehst." : "";
    const int card = cfg_.sound ? cfg_.card + 1 : 0;
    auto set = [this](int i) {
        cfg_.sound = i > 0;
        if (i > 0)
            cfg_.card = i - 1;
        changed();
    };
    MenuRow r;
    r.kind = MenuRow::Choice;
    r.label = "Soundkarte";
    r.value = kCards[static_cast<std::size_t>(card)];
    r.help = "Diese Karte wird nachgebildet. SB 16 stereo klingt am besten." + later;
    r.accept_hint = "Auswählen";
    r.step = [set, card](int dir) { set(wrap(card + dir, static_cast<int>(kCards.size()))); };
    r.accept = [this, set, card] {
        std::vector<Option> options;
        for (std::size_t i = 0; i < kCards.size(); ++i)
            options.push_back({kCards[i], [set, i] { set(static_cast<int>(i)); }});
        pick("Soundkarte", std::move(options), card);
    };
    rows.push_back(std::move(r));
    rows.push_back(toggle_row("Musik", cfg_.music, "Die Musik des Spiels." + later, [this](bool v) {
        cfg_.music = v;
        changed();
    }));
    rows.back().enabled = cfg_.sound;
    rows.push_back(toggle_row("Sprache und Geräusche", cfg_.digital, "Alles, was als Aufnahme abgespielt wird." + later, [this](bool v) {
        cfg_.digital = v;
        changed();
    }));
    rows.back().enabled = cfg_.sound;
}

void SetupUi::rows_input(std::vector<MenuRow>& rows)
{
    rows.push_back(slider_row("Mausgeschwindigkeit", factor(cfg_.mouse_scale), cfg_.mouse_scale, 0.25, 4, 0.05,
                              "Wie schnell der Zeiger im Spiel der Maus folgt.", [this](double v) {
                                  cfg_.mouse_scale = v;
                                  changed();
                              }));
    rows.push_back(text_row("Zusätzliche Tasten: Die linke wirkt im Spiel wie die rechte, alle anderen bleiben, wie sie sind. "
                            "F12 öffnet immer dieses Menü."));
    for (std::size_t i = 0; i < cfg_.keys.size(); ++i) {
        const auto& [from, to] = cfg_.keys[i];
        const std::string name = key_label(SDL_GetScancodeFromName(from.c_str()));
        const SDL_Scancode target = SDL_GetScancodeFromName(to.c_str());
        rows.push_back(action_row(name, "wirkt als " + key_label(target), "Andere Taste wählen oder die Belegung entfernen.",
                                  [this, i, name, target] {
                                      std::vector<Option> options = {{"Belegung entfernen", [this, i] {
                                                                          if (i < cfg_.keys.size())
                                                                              cfg_.keys.erase(cfg_.keys.begin() + static_cast<std::ptrdiff_t>(i));
                                                                          changed();
                                                                      }}};
                                      int current = 0;
                                      for (SDL_Scancode sc : game_keys()) {
                                          if (sc == target)
                                              current = static_cast<int>(options.size());
                                          options.push_back({key_label(sc), [this, i, sc] {
                                                                 if (i < cfg_.keys.size())
                                                                     cfg_.keys[i].second = SDL_GetScancodeName(sc);
                                                                 changed();
                                                             }});
                                      }
                                      pick(name + " wirkt als", std::move(options), current);
                                  }));
        rows.back().accept_hint = "Auswählen";
    }
    rows.push_back(action_row("Taste hinzufügen …", "", "Drücke eine Taste und wähle dann, als welche sie wirken soll.",
                              [this] { start_capture(); }));
}

void SetupUi::rows_pad(std::vector<MenuRow>& rows)
{
    rows.push_back(toggle_row("Gamepad im Spiel benutzen", cfg_.pad, "Dieses Menü lässt sich immer mit dem Gamepad bedienen.", [this](bool v) {
        cfg_.pad = v;
        changed();
    }));
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    const char* name = n > 0 ? SDL_GetGamepadNameForID(ids[0]) : nullptr;
    rows.push_back(text_row(n > 0 ? std::string("Angeschlossen: ") + (name ? name : "Gamepad") : "Kein Gamepad angeschlossen."));
    SDL_free(ids);
    char speed[16];
    std::snprintf(speed, sizeof speed, "%.0f", cfg_.pad_speed);
    rows.push_back(slider_row("Zeigergeschwindigkeit", speed, cfg_.pad_speed, 1, 40, 1,
                              "Der linke Stick bewegt den Zeiger im Spiel.", [this](double v) {
                                  cfg_.pad_speed = v;
                                  changed();
                              }));
    rows.back().enabled = cfg_.pad;
    for (SDL_GamepadButton b : pad_buttons()) {
        const std::string key = SDL_GetGamepadStringForButton(b);
        const auto it = cfg_.pad_buttons.find(key);
        const PadAction now = it == cfg_.pad_buttons.end() ? PadAction{} : PadAction::parse(it->second);
        rows.push_back(action_row(pad_button_label(b), pad_action_label(now), "Was diese Taste im Spiel macht.", [this, b, key, now] {
            std::vector<PadAction> actions = {{PadAction::None, SDL_SCANCODE_UNKNOWN},
                                              {PadAction::MouseLeft, SDL_SCANCODE_UNKNOWN},
                                              {PadAction::MouseRight, SDL_SCANCODE_UNKNOWN},
                                              {PadAction::Settings, SDL_SCANCODE_UNKNOWN}};
            for (SDL_Scancode sc : game_keys())
                actions.push_back({PadAction::Key, sc});
            std::vector<Option> options;
            int current = 0;
            for (const auto& a : actions) {
                if (a.kind == now.kind && a.key == now.key)
                    current = static_cast<int>(options.size());
                options.push_back({pad_action_label(a), [this, key, a] {
                                       cfg_.pad_buttons[key] = a.to_string();
                                       changed();
                                   }});
            }
            pick(pad_button_label(b), std::move(options), current);
        }));
        rows.back().enabled = cfg_.pad;
        rows.back().accept_hint = "Auswählen";
    }
    rows.push_back(action_row("Alles zurücksetzen", "", "Stellt Tasten und Zeigergeschwindigkeit des Gamepads auf die Vorgaben.", [this] {
        cfg_.pad_buttons = Config().pad_buttons;
        cfg_.pad_speed = Config().pad_speed;
        changed();
    }));
    rows.back().enabled = cfg_.pad;
}

void SetupUi::build_setup(MenuPage& p)
{
    p.id = "setup";
    p.title = "EINRICHTUNG";
    p.rows.push_back(text_row("Gebraucht wird die Datei BIFI.PAK vom Original-Datenträger. Sie bleibt, wo sie ist, es wird nichts kopiert."));
    p.rows.push_back(action_row("Ordner mit BIFI.PAK", cfg_.data_dir.empty() ? "Auswählen …" : path_text(cfg_.data_dir),
                                mode_ == Mode::InGame ? "Ein anderer Ordner wirkt, wenn du das nächste Mal auf „Spielen“ gehst."
                                                      : "Wähle den Ordner, in dem BIFI.PAK liegt.",
                                [this] { show_folder({}); }));
    p.rows.back().accept_hint = "Auswählen";
    p.rows.push_back(text_row(data_status_, data_ok_ ? MenuRow::Good : MenuRow::Bad));
    if (!error_.empty())
        p.rows.push_back(text_row(error_, MenuRow::Bad));
    p.rows.push_back(action_row("Spielstand und Einstellungen", path_text(user_dir_), "Öffnet diesen Ordner.", [this] {
        const std::string url = "file://" + path_text(user_dir_);
        if (!SDL_OpenURL(url.c_str()))
            SDL_Log("open folder: %s", SDL_GetError());
    }));
    p.rows.back().accept_hint = "Öffnen";
    p.rows.push_back(action_row("Fertig", "", "Zurück zum Menü.", [this] { go(Page::Home); }));
}

void SetupUi::show_folder(const std::filesystem::path& dir)
{
    if (page_ != Page::Folders)
        folders_from_ = page_;
    trail_.clear();
    if (!dir.empty())
        trail_.push_back(dir);
    read_folder();
    go(Page::Folders);
}

void SetupUi::read_folder()
{
    folder_rows_.clear();
    folder_error_.clear();
    auto enter = [this](const std::filesystem::path& dir) {
        return [this, dir] {
            trail_.push_back(dir);
            read_folder();
        };
    };
    if (trail_.empty()) {
        for (const auto& place : folder_places(cfg_.data_dir)) {
            folder_rows_.push_back(action_row(place.label, path_text(place.path), "", enter(place.path)));
            folder_rows_.back().accept_hint = "Öffnen";
        }
        return;
    }
    const std::filesystem::path dir = trail_.back();
    std::vector<std::filesystem::path> folders;
    const bool readable = list_folders(dir, folders);
    if (!readable)
        folder_error_ = "Dieser Ordner lässt sich nicht öffnen.";
    folder_rows_.push_back(action_row("Diesen Ordner nehmen", find_pak(dir) ? "BIFI.PAK gefunden" : "keine BIFI.PAK", "",
                                      [this] { take_folder(); }));
    folder_rows_.back().accept_hint = "Auswählen";
    if (dir.has_parent_path() && dir.parent_path() != dir) {
        folder_rows_.push_back(action_row("Eine Ebene höher", path_text(dir.parent_path()), "", enter(dir.parent_path())));
        folder_rows_.back().accept_hint = "Öffnen";
    }
    for (const auto& sub : folders) {
        folder_rows_.push_back(action_row(path_text(sub.filename()), "", "", enter(sub)));
        folder_rows_.back().accept_hint = "Öffnen";
    }
}

void SetupUi::take_folder()
{
    std::string why;
    if (!probe(trail_.back(), why)) {
        folder_error_ = why;
        return;
    }
    cfg_.data_dir = std::filesystem::absolute(trail_.back());
    error_.clear();
    check_data();
    changed();
    menu_.mark("home", 0);
    go(folders_from_);
}

void SetupUi::build_folders(MenuPage& p)
{
    p.id = "folders:" + (trail_.empty() ? "" : path_text(trail_.back())); // going back finds the old row
    p.title = "ORDNER MIT BIFI.PAK";
    p.rows = folder_rows_;
    p.message = folder_error_;
    p.status = trail_.empty() ? "Wo soll gesucht werden?" : path_text(trail_.back());
}

bool run_menu(Display& display, SetupUi& ui, SetupUi::Page page)
{
    ui.open(SetupUi::Mode::Launcher, page);
    SDL_SetWindowRelativeMouseMode(display.window(), false);
    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                ui.close();
                return false;
            }
            ui.event(ev);
        }
        display.draw();
        const auto r = ui.frame();
        SDL_RenderPresent(display.renderer());
        if (r == SetupUi::Result::Play)
            return true;
        if (r == SetupUi::Result::Quit)
            return false;
        SDL_Delay(16);
    }
}

} // namespace bifi::platform
