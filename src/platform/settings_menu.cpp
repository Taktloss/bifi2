// Bi-Fi 2 source port – settings menu (F12, not original). Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/settings_menu.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "platform/datapath.h"

namespace bifi::platform {

namespace {

// PSMCFG4.DAT (docs/STRUCTURES.md): +16h music on, +1Ah digital on, +22h card type 0–5.
constexpr std::size_t kMusic = 0x16, kDigital = 0x1A, kType = 0x22;
const char* const kCards[] = {"keine", "SB 1.x", "SB 2.0", "SB Pro", "SB 16 mono", "SB 16 stereo",
                              "SB-kompatibel"};
constexpr double kMouse[] = {0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 3, 4};

constexpr float kX = 16, kY = 36, kLine = 14, kW = 288; // 36 characters

int u16(const std::vector<std::uint8_t>& d, std::size_t o) { return d[o] | d[o + 1] << 8; }
void set16(std::vector<std::uint8_t>& d, std::size_t o, int v)
{
    d[o] = static_cast<std::uint8_t>(v);
    d[o + 1] = static_cast<std::uint8_t>(v >> 8);
}

// The SDL debug font has ASCII only.
std::string ascii(const std::string& s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            switch (static_cast<unsigned char>(s[++i])) {
            case 0xA4: out += "ae"; break;
            case 0xB6: out += "oe"; break;
            case 0xBC: out += "ue"; break;
            case 0x84: out += "Ae"; break;
            case 0x96: out += "Oe"; break;
            case 0x9C: out += "Ue"; break;
            case 0x9F: out += "ss"; break;
            default: out += '?';
            }
        } else {
            out += c < 0x80 ? static_cast<char>(c) : '?';
        }
    }
    return out;
}

} // namespace

SettingsMenu::SettingsMenu(Config& cfg, std::filesystem::path user_dir, SDL_Window* win)
    : cfg_(cfg), psm_path_(std::move(user_dir) / "PSMCFG4.DAT"), win_(win)
{
}

void SettingsMenu::open()
{
    psm_.clear();
    if (std::ifstream f(psm_path_, std::ios::binary); f)
        psm_.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    psm_dirty_ = false;
    sel_ = 0;
    open_ = true;
}

void SettingsMenu::close()
{
    open_ = false;
    cfg_.save();
    if (psm_dirty_ && psm_ok()) {
        std::ofstream f(psm_path_, std::ios::binary);
        f.write(reinterpret_cast<const char*>(psm_.data()), static_cast<std::streamsize>(psm_.size()));
    }
}

int SettingsMenu::card() const
{
    if (!cfg_.sound)
        return -1;
    return psm_ok() ? std::clamp(u16(psm_, kType), 0, 5) : 4;
}

std::string SettingsMenu::label(int item) const
{
    switch (item) {
    case Card: return "Soundkarte";
    case Music: return "Musik (FM)";
    case Digital: return "Digitalton";
    case Mouse: return "Mausgeschwindigkeit";
    case Fullscreen: return "Vollbild";
    case Scale: return "Fenstergröße";
    case DataDir: return "Datenordner";
    case Back: return "Zurück zum Spiel";
    }
    return {};
}

std::string SettingsMenu::value(int item) const
{
    char buf[32];
    switch (item) {
    case Card: return kCards[card() + 1];
    case Music: return !psm_ok() ? "-" : u16(psm_, kMusic) == 1 ? "an" : "aus";
    case Digital: return !psm_ok() ? "-" : u16(psm_, kDigital) == 1 ? "an" : "aus";
    case Mouse:
        std::snprintf(buf, sizeof buf, "%.2gx", cfg_.mouse_scale);
        return buf;
    case Fullscreen: return cfg_.fullscreen ? "an" : "aus";
    case Scale:
        std::snprintf(buf, sizeof buf, "%dx", cfg_.scale);
        return buf;
    case DataDir: {
        auto s = cfg_.data_dir.u8string();
        std::string p(s.begin(), s.end());
        return p.size() > 24 ? "..." + p.substr(p.size() - 21) : p;
    }
    }
    return {};
}

void SettingsMenu::apply_window()
{
    SDL_SetWindowFullscreen(win_, cfg_.fullscreen);
    if (!cfg_.fullscreen)
        SDL_SetWindowSize(win_, 320 * cfg_.scale, 240 * cfg_.scale);
}

void SettingsMenu::change(int item, int dir)
{
    const int step = dir == 0 ? 1 : dir;
    switch (item) {
    case Card: {
        const int c = (card() + 1 + step + 7) % 7 - 1;
        cfg_.sound = c >= 0;
        if (c >= 0 && psm_ok()) {
            set16(psm_, kType, c);
            psm_dirty_ = true;
        }
        break;
    }
    case Music:
    case Digital:
        if (psm_ok()) {
            const std::size_t o = item == Music ? kMusic : kDigital;
            set16(psm_, o, u16(psm_, o) == 1 ? 0 : 1);
            psm_dirty_ = true;
        }
        break;
    case Mouse: {
        int i = 0;
        while (i + 1 < static_cast<int>(std::size(kMouse)) && kMouse[i] < cfg_.mouse_scale - 1e-6)
            ++i;
        i = std::clamp(i + step, 0, static_cast<int>(std::size(kMouse)) - 1);
        cfg_.mouse_scale = kMouse[i];
        break;
    }
    case Fullscreen:
        cfg_.fullscreen = !cfg_.fullscreen;
        apply_window();
        break;
    case Scale:
        cfg_.scale = std::clamp(cfg_.scale + step, 1, 6);
        apply_window();
        break;
    case DataDir:
        if (dir == 0) {
            if (auto dir_new = ask_data_folder(win_, cfg_.data_dir)) {
                if (find_pak(*dir_new))
                    cfg_.data_dir = std::filesystem::absolute(*dir_new);
                else
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Bi-Fi 2",
                                             "Dieser Ordner enthält keine BIFI.PAK.", win_);
            }
        }
        break;
    case Back:
        if (dir == 0)
            close();
        break;
    }
}

bool SettingsMenu::event(const SDL_Event& ev)
{
    if (ev.type == SDL_EVENT_KEY_DOWN) {
        switch (ev.key.scancode) {
        case SDL_SCANCODE_ESCAPE:
        case kSettingsKey:
            if (!ev.key.repeat)
                close();
            break;
        case SDL_SCANCODE_UP: sel_ = (sel_ + Count - 1) % Count; break;
        case SDL_SCANCODE_DOWN: sel_ = (sel_ + 1) % Count; break;
        case SDL_SCANCODE_LEFT: change(sel_, -1); break;
        case SDL_SCANCODE_RIGHT: change(sel_, +1); break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE: change(sel_, 0); break;
        default: break;
        }
    } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        // Click only (no hover: leaving the relative mouse mode warps the pointer and would
        // select whatever line lies under it). Left: as Enter, right: one step back.
        const float x = ev.button.x, y = ev.button.y;
        const int i = static_cast<int>((y - kY + 3) / kLine);
        if (x >= kX - 8 && x < kX + kW && y >= kY - 3 && i >= 0 && i < Count) {
            sel_ = i;
            change(i, ev.button.button == SDL_BUTTON_RIGHT ? -1 : 0);
        }
    }
    return open_;
}

void SettingsMenu::render(SDL_Renderer* ren) const
{
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 24, 220);
    const SDL_FRect box{kX - 8, 10, kW + 16, 220};
    SDL_RenderFillRect(ren, &box);
    SDL_SetRenderDrawColor(ren, 120, 120, 200, 255);
    SDL_RenderRect(ren, &box);
    SDL_SetRenderDrawColor(ren, 255, 255, 120, 255);
    SDL_RenderDebugText(ren, kX, 18, "Einstellungen (Port)");
    for (int i = 0; i < Count; ++i) {
        const float y = kY + kLine * static_cast<float>(i);
        if (i == sel_) {
            SDL_SetRenderDrawColor(ren, 60, 60, 140, 255);
            const SDL_FRect bar{kX - 4, y - 3, kW + 8, kLine};
            SDL_RenderFillRect(ren, &bar);
        }
        const bool off = (i == Music || i == Digital) && (!psm_ok() || !cfg_.sound);
        SDL_SetRenderDrawColor(ren, off ? 130 : 230, off ? 130 : 230, off ? 130 : 230, 255);
        SDL_RenderDebugText(ren, kX, y, ascii(label(i)).c_str());
        const std::string v = ascii(value(i));
        if (!v.empty())
            SDL_RenderDebugText(ren, kX + kW - 8 * static_cast<float>(v.size()), y, v.c_str());
    }
    SDL_SetRenderDrawColor(ren, 170, 170, 170, 255);
    const float fy = kY + kLine * static_cast<float>(static_cast<int>(Count)) + 12;
    SDL_RenderDebugText(ren, kX, fy, ascii("Pfeile/Enter/Maus, Esc/F12: zurück").c_str());
    SDL_RenderDebugText(ren, kX, fy + 12, ascii("Ton, Datenordner: ab nächstem Start").c_str());
    if (!psm_ok())
        SDL_RenderDebugText(ren, kX, fy + 24, ascii("PSMCFG4.DAT fehlt (erst nach Start)").c_str());
}

} // namespace bifi::platform
