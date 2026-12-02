// Bi-Fi 2 source port – setup screen (not original). Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/setup_ui.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <exception>

#include "data/manifest.h"
#include "data/pak.h"
#include "platform/config.h"
#include "platform/datapath.h"
#include "platform/display.h"
#include "platform/input_map.h"

namespace bifi::platform {

namespace {

std::string u8(const std::filesystem::path& p)
{
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

const char* const kCards[] = {"keine", "SB 1.x", "SB 2.0", "SB Pro", "SB 16 mono", "SB 16 stereo",
                              "SB-kompatibel"};
const char* const kAspects[] = {"4:3 wie am Röhrenmonitor", "Quadratische Pixel (16:10)"};
const char* const kFilters[] = {"Scharf (nächster Nachbar)", "Weich (bilinear)", "Scharf-weich"};

void hint(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

void heading(const char* text)
{
    ImGui::Spacing();
    ImGui::SeparatorText(text);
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
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    ImGui_ImplSDL3_InitForSDLRenderer(display_.window(), display_.renderer());
    ImGui_ImplSDLRenderer3_Init(display_.renderer());
    check_data();
}

SetupUi::~SetupUi()
{
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void SetupUi::open(Mode mode)
{
    mode_ = mode;
    open_ = true;
    capture_ = false;
    check_data();
}

void SetupUi::close()
{
    open_ = false;
    capture_ = false;
    cfg_.export_psmcfg(user_dir_);
    cfg_.save();
}

void SetupUi::changed(bool resize)
{
    display_.apply(cfg_, resize);
    ++generation_;
}

void SetupUi::check_data()
{
    data_ok_ = false;
    if (cfg_.data_dir.empty()) {
        data_status_ = "Noch kein Ordner gewählt.";
        return;
    }
    const auto pak = find_pak(cfg_.data_dir);
    if (!pak) {
        data_status_ = "In diesem Ordner liegt keine BIFI.PAK.";
        return;
    }
    try {
        const auto archive = data::PakArchive::open(*pak);
        if (auto problem = data::check_manifest(archive); !problem.empty()) {
            data_status_ = "BIFI.PAK passt nicht zur bekannten Fassung: " + problem;
            return;
        }
    } catch (const std::exception& e) {
        data_status_ = std::string("BIFI.PAK ist nicht lesbar: ") + e.what();
        return;
    }
    data_ok_ = true;
    data_status_ = "BIFI.PAK gefunden, deutsche Fassung von 1994 erkannt.";
}

// Font and sizes follow the window height (integer steps: the built-in font stays crisp).
void SetupUi::update_font()
{
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(display_.renderer(), &w, &h);
    const int scale = std::clamp(std::min(w / 640, h / 480), 1, 4);
    if (scale == font_scale_)
        return;
    font_scale_ = scale;
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFontConfig fc;
    fc.SizePixels = 13.0f * static_cast<float>(scale);
    io.Fonts->AddFontDefault(&fc);
    ImGui_ImplSDLRenderer3_DestroyFontsTexture();
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();
    ImGui::StyleColorsDark();
    style.WindowRounding = 4;
    style.FrameRounding = 3;
    style.ScaleAllSizes(static_cast<float>(scale));
}

SetupUi::Result SetupUi::event(const SDL_Event& ev)
{
    if (capture_ && ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
        capture_ = false;
        if (ev.key.scancode != SDL_SCANCODE_F12 && ev.key.scancode != SDL_SCANCODE_UNKNOWN) {
            const std::string name = SDL_GetScancodeName(ev.key.scancode);
            auto it = std::find_if(cfg_.keys.begin(), cfg_.keys.end(),
                                   [&](const auto& k) { return k.first == name; });
            if (it == cfg_.keys.end())
                cfg_.keys.emplace_back(name, name);
            changed();
        }
        return Result::None; // the key is not passed to ImGui
    }
    if (mode_ == Mode::InGame && ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat &&
        (ev.key.scancode == SDL_SCANCODE_F12 || ev.key.scancode == SDL_SCANCODE_ESCAPE)) {
        close();
        return Result::Resume;
    }
    ImGui_ImplSDL3_ProcessEvent(&ev);
    return Result::None;
}

SetupUi::Result SetupUi::frame()
{
    update_font();
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    Result result = Result::None;
    const ImGuiIO& io = ImGui::GetIO();
    const float k = static_cast<float>(font_scale_);
    const ImVec2 size(std::min(io.DisplaySize.x - 16 * k, 600 * k), std::min(io.DisplaySize.y - 16 * k, 440 * k));
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x / 2, io.DisplaySize.y / 2), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(mode_ == Mode::InGame ? 0.92f : 1.0f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin(mode_ == Mode::Launcher ? "Bi-Fi 2 - Action in Hollywood: Einrichtung"
                                             : "Bi-Fi 2: Einstellungen (Spiel angehalten)",
                     nullptr, flags)) {
        const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2;
        if (ImGui::BeginChild("pages", ImVec2(0, -footer))) {
            if (ImGui::BeginTabBar("tabs")) {
                if (ImGui::BeginTabItem("Spieldaten")) {
                    page_data();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Grafik")) {
                    page_display();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Ton")) {
                    page_sound();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Steuerung")) {
                    page_input();
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
        ImGui::EndChild();
        ImGui::Separator();
        if (mode_ == Mode::Launcher) {
            ImGui::BeginDisabled(!data_ok_);
            if (ImGui::Button("  Spielen  ")) {
                cfg_.setup_done = true;
                close();
                result = Result::Play;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Beenden")) {
                close();
                result = Result::Quit;
            }
            if (!data_ok_) {
                ImGui::SameLine();
                hint("Erst den Datenordner wählen.");
            }
        } else {
            if (ImGui::Button("Zurück zum Spiel")) {
                close();
                result = Result::Resume;
            }
            ImGui::SameLine();
            if (ImGui::Button("Spiel beenden")) {
                close();
                result = Result::Quit;
            }
            ImGui::SameLine();
            hint("Esc/F12: zurück");
        }
    }
    ImGui::End();
    ImGui::Render();
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), display_.renderer());
    return result;
}

void SetupUi::page_data()
{
    heading("Original-Spieldaten");
    hint("Gebraucht wird die Datei BIFI.PAK vom Original-Datenträger. Der Port entpackt sie "
         "selbst; nichts wird kopiert. Die Spieldaten sind nicht Teil dieses Programms.");
    ImGui::Spacing();
    ImGui::Text("Ordner:");
    ImGui::SameLine();
    ImGui::TextWrapped("%s", cfg_.data_dir.empty() ? "(keiner)" : u8(cfg_.data_dir).c_str());
    const ImVec4 col = data_ok_ ? ImVec4(0.45f, 0.85f, 0.45f, 1) : ImVec4(0.95f, 0.45f, 0.4f, 1);
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::TextWrapped("%s", data_status_.c_str());
    ImGui::PopStyleColor();
    if (!error_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.45f, 0.4f, 1));
        ImGui::TextWrapped("%s", error_.c_str());
        ImGui::PopStyleColor();
    }
    if (ImGui::Button("Ordner wählen...")) {
        if (auto dir = ask_data_folder(display_.window(), cfg_.data_dir)) {
            cfg_.data_dir = std::filesystem::absolute(*dir);
            error_.clear();
            check_data();
            changed();
        }
    }
    if (mode_ == Mode::InGame)
        hint("Ein anderer Datenordner wirkt ab dem nächsten Start.");

    heading("Benutzerordner");
    hint("Spielstand, Einstellungen (bifi2.cfg) und die Tonkonfiguration PSMCFG4.DAT:");
    ImGui::TextWrapped("%s", u8(user_dir_).c_str());
    if (ImGui::Button("Ordner öffnen")) {
        std::string url = "file://" + u8(user_dir_);
        if (!SDL_OpenURL(url.c_str()))
            SDL_Log("open folder: %s", SDL_GetError());
    }
}

void SetupUi::page_display()
{
    heading("Fenster");
    if (ImGui::Checkbox("Vollbild", &cfg_.fullscreen))
        changed(true);
    ImGui::BeginDisabled(cfg_.fullscreen);
    if (ImGui::SliderInt("Fenstergröße", &cfg_.scale, 1, 6, "%dx 320x240"))
        changed(true);
    ImGui::EndDisabled();

    heading("Bild");
    if (ImGui::Combo("Seitenverhältnis", &cfg_.aspect, kAspects, IM_ARRAYSIZE(kAspects)))
        changed();
    if (ImGui::Checkbox("Nur ganzzahlig skalieren (pixelgenau)", &cfg_.integer_scale))
        changed();
    if (ImGui::Combo("Filter", &cfg_.filter, kFilters, IM_ARRAYSIZE(kFilters)))
        changed();
    if (ImGui::SliderInt("Scanlines", &cfg_.scanlines, 0, 100, cfg_.scanlines ? "%d %%" : "aus"))
        changed();
    hint("Das Original lief auf einem 4:3-Monitor (320x200 mit hohen Pixeln). "
         "Scharf-weich vergrößert erst ganzzahlig und glättet nur den Rest.");

    heading("Bildrate");
    const int rate = display_.display_rate();
    std::string monitor = "Monitor (VSync";
    monitor += rate > 0 ? ", " + std::to_string(rate) + " Hz)" : ")";
    std::string preview = cfg_.frame_rate == 0 ? monitor : std::to_string(cfg_.frame_rate) + " Hz";
    if (ImGui::BeginCombo("Bilder je Sekunde", preview.c_str())) {
        for (int r : Config::kFrameRates) {
            const std::string label = std::to_string(r) + " Hz" + (r == 60 ? " (Standard)" : "");
            if (ImGui::Selectable(label.c_str(), cfg_.frame_rate == r)) {
                cfg_.frame_rate = r;
                changed();
            }
        }
        if (ImGui::Selectable(monitor.c_str(), cfg_.frame_rate == 0)) {
            cfg_.frame_rate = 0;
            changed();
        }
        ImGui::EndCombo();
    }
    hint("Die Spiellogik rechnet in Echtzeit. Stellen, die auf den Bildstrahl warten "
         "(Überblendungen im Intro u. a.), laufen im Bildtakt; das Original lief mit 70 Hz (VGA).");
    if (mode_ == Mode::InGame)
        hint("Die Bildrate wirkt ab dem nächsten Start.");
}

void SetupUi::page_sound()
{
    heading("Soundkarte");
    int card = cfg_.sound ? cfg_.card + 1 : 0;
    if (ImGui::Combo("Karte", &card, kCards, IM_ARRAYSIZE(kCards))) {
        cfg_.sound = card > 0;
        if (card > 0)
            cfg_.card = card - 1;
        changed();
    }
    ImGui::BeginDisabled(!cfg_.sound);
    if (ImGui::Checkbox("Musik (FM)", &cfg_.music))
        changed();
    if (ImGui::Checkbox("Digitalton (Sprache und Geräusche)", &cfg_.digital))
        changed();
    ImGui::EndDisabled();
    hint("Wie das Original-Setup PSMCFG4.EXE: Die Karte wird nachgebildet (Port 220h, "
         "FM 388h). Standard ist SB 16 stereo.");
    if (mode_ == Mode::InGame)
        hint("Änderungen am Ton wirken ab dem nächsten Start.");
}

void SetupUi::page_input()
{
    heading("Maus");
    float ms = static_cast<float>(cfg_.mouse_scale);
    if (ImGui::SliderFloat("Mausgeschwindigkeit", &ms, 0.25f, 4.0f, "%.2fx")) {
        cfg_.mouse_scale = ms;
        changed();
    }

    heading("Tastenbelegung");
    hint("Zusätzliche Belegungen: Die linke Taste wirkt im Spiel wie die rechte. "
         "Alle anderen Tasten bleiben, wie sie sind. F12 öffnet immer die Einstellungen.");
    int remove = -1;
    for (std::size_t i = 0; i < cfg_.keys.size(); ++i) {
        auto& [from, to] = cfg_.keys[i];
        ImGui::PushID(static_cast<int>(i));
        const SDL_Scancode fs = SDL_GetScancodeFromName(from.c_str());
        const SDL_Scancode ts = SDL_GetScancodeFromName(to.c_str());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", key_label(fs).c_str());
        ImGui::SameLine(160 * static_cast<float>(font_scale_));
        ImGui::Text("wirkt als");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(170 * static_cast<float>(font_scale_));
        if (ImGui::BeginCombo("##to", key_label(ts).c_str())) {
            for (SDL_Scancode sc : game_keys())
                if (ImGui::Selectable(key_label(sc).c_str(), sc == ts)) {
                    to = SDL_GetScancodeName(sc);
                    changed();
                } else if (sc == ts) {
                    ImGui::SetItemDefaultFocus();
                }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Entfernen"))
            remove = static_cast<int>(i);
        ImGui::PopID();
    }
    if (remove >= 0) {
        cfg_.keys.erase(cfg_.keys.begin() + remove);
        changed();
    }
    if (capture_) {
        ImGui::TextColored(ImVec4(1, 0.85f, 0.3f, 1), "Bitte die Taste drücken, die belegt werden soll ...");
        ImGui::SameLine();
        if (ImGui::Button("Abbrechen"))
            capture_ = false;
    } else if (ImGui::Button("Taste hinzufügen...")) {
        capture_ = true;
    }

    heading("Gamepad");
    if (ImGui::Checkbox("Gamepad benutzen", &cfg_.pad))
        changed();
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    const char* name = n > 0 ? SDL_GetGamepadNameForID(ids[0]) : nullptr;
    ImGui::SameLine();
    hint(n > 0 ? (std::string("Angeschlossen: ") + (name ? name : "Gamepad")).c_str()
               : "Kein Gamepad angeschlossen.");
    SDL_free(ids);
    ImGui::BeginDisabled(!cfg_.pad);
    float ps = static_cast<float>(cfg_.pad_speed);
    if (ImGui::SliderFloat("Stick-Geschwindigkeit", &ps, 1, 40, "%.0f")) {
        cfg_.pad_speed = ps;
        changed();
    }
    hint("Der linke Stick bewegt den Mauszeiger.");
    for (SDL_GamepadButton b : pad_buttons()) {
        const std::string key = SDL_GetGamepadStringForButton(b);
        auto it = cfg_.pad_buttons.find(key);
        const PadAction cur = it == cfg_.pad_buttons.end() ? PadAction{} : PadAction::parse(it->second);
        ImGui::PushID(key.c_str());
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", pad_button_label(b).c_str());
        ImGui::SameLine(200 * static_cast<float>(font_scale_));
        ImGui::SetNextItemWidth(200 * static_cast<float>(font_scale_));
        if (ImGui::BeginCombo("##act", pad_action_label(cur).c_str())) {
            auto option = [&](const PadAction& a) {
                const bool sel = a.kind == cur.kind && a.key == cur.key;
                if (ImGui::Selectable(pad_action_label(a).c_str(), sel)) {
                    cfg_.pad_buttons[key] = a.to_string();
                    changed();
                } else if (sel) {
                    ImGui::SetItemDefaultFocus();
                }
            };
            option({PadAction::None, SDL_SCANCODE_UNKNOWN});
            option({PadAction::MouseLeft, SDL_SCANCODE_UNKNOWN});
            option({PadAction::MouseRight, SDL_SCANCODE_UNKNOWN});
            option({PadAction::Settings, SDL_SCANCODE_UNKNOWN});
            for (SDL_Scancode sc : game_keys())
                option({PadAction::Key, sc});
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }
    if (ImGui::Button("Gamepad-Belegung zurücksetzen")) {
        cfg_.pad_buttons = Config().pad_buttons;
        cfg_.pad_speed = Config().pad_speed;
        changed();
    }
    ImGui::EndDisabled();
}

bool run_setup(Display& display, SetupUi& ui)
{
    ui.open(SetupUi::Mode::Launcher);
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
