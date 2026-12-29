// Bi-Fi 2 source port – look of the menu (drawn film set, not from the game).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/menu_look.h"

#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>

namespace bifi::platform::look {

namespace {

#include "platform/fonts/fonts.inc"

constexpr std::size_t kFonts = 6;
std::array<ImFont*, kFonts> g_fonts{};
std::array<int, kFonts> g_pixels{};
ImFontAtlas* g_atlas = nullptr; // the fonts belong to this ImGui context

ImFont* font_of(Font f) { return g_fonts[static_cast<std::size_t>(f)]; }

} // namespace

float font_size(Font f, float k)
{
    switch (f) {
    case Font::Slate: return 9.2f;
    case Font::Entry: return 5.6f;
    case Font::Title: return 6.0f;
    case Font::Tab: return 3.3f;
    case Font::Text: return 3.3f * k;
    case Font::Small: return 2.7f * k;
    }
    return 3;
}

Frame begin_frame(float w, float h)
{
    Frame f;
    f.win_size = {w, h};
    f.u = std::max(1.0f, std::min(h / 100, w / (400.0f / 3)));
    f.width = std::min(w / f.u, 1600.0f / 9);
    f.origin = {(w - f.width * f.u) / 2, (h - 100 * f.u) / 2};
    f.text_k = std::clamp(3.6f / f.u, 1.0f, 1.45f);

    std::array<int, kFonts> px;
    for (std::size_t i = 0; i < kFonts; ++i)
        px[i] = std::max(8, static_cast<int>(std::lround(font_size(static_cast<Font>(i), f.text_k) * f.u)));
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    if (px != g_pixels || atlas != g_atlas) {
        g_pixels = px;
        g_atlas = atlas;
        atlas->Clear();
        // Folder names may contain other letters: Latin Extended-A, dashes, quotes, bullet, dots.
        static const ImWchar kLatin[] = {0x20, 0x17F, 0x2013, 0x201E, 0x2022, 0x2026, 0};
        static const ImWchar kGerman[] = {0x20, 0xFF, 0};
        for (std::size_t i = 0; i < kFonts; ++i) {
            const bool text = static_cast<Font>(i) >= Font::Text;
            ImFontConfig c;
            c.OversampleH = c.OversampleV = 1;
            const auto size = static_cast<float>(px[i]);
            g_fonts[i] = text ? atlas->AddFontFromMemoryCompressedTTF(Text_compressed_data, static_cast<int>(Text_compressed_size), size, &c, kLatin)
                              : atlas->AddFontFromMemoryCompressedTTF(Title_compressed_data, static_cast<int>(Title_compressed_size), size, &c, kGerman);
        }
        ImGui_ImplSDLRenderer3_DestroyFontsTexture(); // built again by NewFrame
    }
    return f;
}

float text_width(const Frame& f, Font font, const char* s)
{
    ImFont* p = font_of(font);
    return p->CalcTextSizeA(p->FontSize, FLT_MAX, 0, s).x / f.u;
}

float text_height(const Frame& f, Font font, const char* s, float wrap)
{
    ImFont* p = font_of(font);
    return p->CalcTextSizeA(p->FontSize, FLT_MAX, wrap * f.u, s).y / f.u;
}

float write(const Frame& f, Font font, float x, float y, ImU32 colour, const char* s, float wrap)
{
    ImFont* p = font_of(font);
    ImVec2 pos = f.at(x, y);
    pos = {std::round(pos.x), std::round(pos.y)};
    f.dl->AddText(p, p->FontSize, pos, colour, s, nullptr, wrap * f.u);
    return text_height(f, font, s, wrap);
}

void stripes(const Frame& f, float x, float y, float w, float h, int count)
{
    const ImVec2 a = f.at(x, y), b = f.at(x + w, y + h);
    f.dl->PushClipRect(a, b, true);
    f.dl->AddRectFilled(a, b, kCream);
    const float s = w / static_cast<float>(count);
    for (int i = -1 - static_cast<int>(h / s); i <= count; ++i) {
        const float l = x + static_cast<float>(i) * s;
        f.dl->AddQuadFilled(f.at(l, y + h), f.at(l + h, y), f.at(l + h + s / 2, y), f.at(l + s / 2, y + h), kInk);
    }
    f.dl->PopClipRect();
}

namespace {

// The five drawn scenes of the film strip, in a unit square.
void scene(ImDrawList* dl, int which, auto&& at, float px)
{
    auto quad = [&](float x0, float y0, float x1, float y1, ImU32 c) {
        dl->AddQuadFilled(at(x0, y0), at(x1, y0), at(x1, y1), at(x0, y1), c);
    };
    auto disc = [&](float x, float y, float r, ImU32 c) { dl->AddCircleFilled(at(x, y), r * px, c); };
    const ImU32 dark = IM_COL32(24, 18, 28, 255);
    switch (which) {
    case 0: // western
        quad(0, 0, 1, 1, IM_COL32(222, 134, 44, 255));
        disc(0.72f, 0.42f, 0.17f, IM_COL32(255, 226, 140, 255));
        quad(0, 0.74f, 1, 1, IM_COL32(120, 54, 24, 255));
        quad(0.24f, 0.26f, 0.35f, 0.82f, dark);
        quad(0.10f, 0.42f, 0.17f, 0.60f, dark);
        quad(0.10f, 0.54f, 0.26f, 0.61f, dark);
        quad(0.42f, 0.34f, 0.49f, 0.54f, dark);
        quad(0.33f, 0.48f, 0.49f, 0.55f, dark);
        break;
    case 1: // science fiction
        quad(0, 0, 1, 1, IM_COL32(30, 32, 84, 255));
        for (const auto& s : {ImVec2(0.12f, 0.2f), ImVec2(0.3f, 0.62f), ImVec2(0.86f, 0.18f), ImVec2(0.8f, 0.8f), ImVec2(0.14f, 0.84f)})
            disc(s.x, s.y, 0.02f, kCream);
        disc(0.54f, 0.48f, 0.23f, IM_COL32(86, 178, 196, 255));
        dl->AddQuadFilled(at(0.14f, 0.60f), at(0.92f, 0.32f), at(0.94f, 0.37f), at(0.16f, 0.65f), IM_COL32(240, 208, 130, 255));
        break;
    case 2: // big city at night
        quad(0, 0, 1, 1, IM_COL32(78, 60, 150, 255));
        disc(0.78f, 0.22f, 0.10f, IM_COL32(250, 240, 200, 255));
        for (int i = 0; i < 5; ++i) {
            static constexpr float top[5] = {0.52f, 0.30f, 0.60f, 0.42f, 0.56f};
            const float x = 0.2f * static_cast<float>(i);
            quad(x, top[i], x + 0.18f, 1, dark);
            for (float y = top[i] + 0.07f; y < 0.92f; y += 0.13f)
                quad(x + 0.05f, y, x + 0.12f, y + 0.05f, IM_COL32(255, 214, 110, 255));
        }
        break;
    case 3: // sea
        quad(0, 0, 1, 1, IM_COL32(92, 176, 214, 255));
        disc(0.2f, 0.22f, 0.11f, IM_COL32(255, 236, 160, 255));
        dl->AddTriangleFilled(at(0.52f, 0.20f), at(0.82f, 0.62f), at(0.52f, 0.62f), kCream);
        dl->AddTriangleFilled(at(0.48f, 0.28f), at(0.48f, 0.62f), at(0.28f, 0.62f), kRed);
        dl->AddQuadFilled(at(0.24f, 0.66f), at(0.86f, 0.66f), at(0.74f, 0.80f), at(0.34f, 0.80f), dark);
        quad(0, 0.78f, 1, 1, IM_COL32(24, 84, 140, 255));
        break;
    default: // haunted house
        quad(0, 0, 1, 1, IM_COL32(38, 110, 92, 255));
        disc(0.74f, 0.28f, 0.14f, IM_COL32(232, 240, 190, 255));
        dl->AddTriangleFilled(at(0.14f, 0.50f), at(0.42f, 0.22f), at(0.70f, 0.50f), dark);
        quad(0.20f, 0.49f, 0.64f, 1, dark);
        quad(0.28f, 0.58f, 0.38f, 0.70f, IM_COL32(255, 200, 80, 255));
        quad(0.47f, 0.58f, 0.57f, 0.70f, IM_COL32(255, 200, 80, 255));
        quad(0, 0.88f, 1, 1, dark);
        break;
    }
}

} // namespace

void backdrop(const Frame& f, double seconds, bool dimmed)
{
    const ImVec2 p = f.win_pos, s = f.win_size, e{p.x + s.x, p.y + s.y};
    ImDrawList* dl = f.dl;
    dl->AddRectFilled(p, e, IM_COL32(190, 12, 12, 255));
    dl->AddTriangleFilled(p, {p.x + s.y * 0.62f, p.y}, {p.x, p.y + s.y * 0.48f}, IM_COL32(248, 44, 16, 255));
    dl->AddTriangleFilled({e.x - s.y, e.y}, {e.x, p.y + s.y * 0.35f}, e, IM_COL32(136, 6, 6, 255));

    // Film strip: slowly running, slightly tilted, at the right edge of the content box.
    const float tilt = 0.07f, c = std::cos(tilt), sn = std::sin(tilt);
    const float half = 15, frame = 23.5f;
    const float shift = static_cast<float>(std::fmod(seconds * 1.2, frame * 5.0));
    const ImVec2 mid = f.at(f.width - 21, 50);
    auto strip = [&](float x, float y) { // u along the strip, from its centre
        return ImVec2(mid.x + (x * c - y * sn) * f.u, mid.y + (x * sn + y * c) * f.u);
    };
    auto quad = [&](float x0, float y0, float x1, float y1, ImU32 col) {
        dl->AddQuadFilled(strip(x0, y0), strip(x1, y0), strip(x1, y1), strip(x0, y1), col);
    };
    const float reach = s.y / f.u / 2 + 12;
    quad(-half, -reach, half, reach, kInk);
    const int first = static_cast<int>(std::floor((-reach + shift) / frame));
    for (int i = first; static_cast<float>(i) * frame - shift < reach; ++i) {
        const float y = static_cast<float>(i) * frame - shift;
        for (int k = 0; k < 5; ++k) {
            const float hy = y + 1 + static_cast<float>(k) * frame / 5;
            quad(-half + 1.3f, hy, -half + 3.3f, hy + 2.7f, kCream);
            quad(half - 3.3f, hy, half - 1.3f, hy + 2.7f, kCream);
        }
        constexpr float side = 20;
        auto at = [&](float x, float yy) { return strip(-side / 2 + x * side, y + 1.6f + yy * side); };
        scene(dl, ((i % 5) + 5) % 5, at, side * f.u);
    }

    // Dark towards the menu, more so behind the pages.
    const ImU32 dark = IM_COL32(20, 2, 2, 222), clear = IM_COL32(20, 2, 2, 0);
    dl->AddRectFilledMultiColor(p, {p.x + s.x * 0.72f, e.y}, dark, clear, clear, dark);
    const ImU32 low = IM_COL32(20, 2, 2, 225); // keeps the hints readable on the film strip
    const float foot = f.at(0, 91).y;
    dl->AddRectFilledMultiColor({p.x, foot - 12 * f.u}, {e.x, foot}, clear, clear, low, low);
    dl->AddRectFilled({p.x, foot}, e, low);
    if (dimmed)
        dl->AddRectFilled(p, e, IM_COL32(20, 2, 2, 120));
}

void over_game(const Frame& f)
{
    const ImVec2 e{f.win_pos.x + f.win_size.x, f.win_pos.y + f.win_size.y};
    f.dl->AddRectFilled(f.win_pos, e, IM_COL32(26, 3, 3, 200));
    const ImU32 clear = IM_COL32(20, 2, 2, 0), low = IM_COL32(20, 2, 2, 235);
    const float foot = f.at(0, 84).y;
    f.dl->AddRectFilledMultiColor({f.win_pos.x, foot - 8 * f.u}, {e.x, foot}, clear, clear, low, low);
    f.dl->AddRectFilled({f.win_pos.x, foot}, e, low);
}

void slate(const Frame& f, float x, float y)
{
    constexpr float w = 74, bar = 4.4f;
    // Raised clapper stick
    const float a = -0.13f, c = std::cos(a), s = std::sin(a);
    auto stick = [&](float px, float py) { return f.at(x + px * c - py * s, y + 9 + px * s + py * c); };
    f.dl->AddQuadFilled(stick(0, 0), stick(w, 0), stick(w, bar), stick(0, bar), kCream);
    constexpr int n = 9;
    constexpr float step = w / n;
    for (int i = 0; i < n; ++i) {
        const float l = static_cast<float>(i) * step;
        f.dl->AddQuadFilled(stick(l + bar * 0.6f, 0), stick(std::min(l + bar * 0.6f + step / 2, w), 0),
                            stick(l + step / 2, bar), stick(l, bar), kInk);
    }
    // Board
    stripes(f, x, y + 14.2f, w, bar, n);
    f.dl->AddRectFilled(f.at(x, y + 14.2f + bar), f.at(x + w, y + 37.5f), kCream);
    f.dl->AddRect(f.at(x, y + 14.2f), f.at(x + w, y + 37.5f), kInk, 0, 0, 0.6f * f.u);
    write(f, Font::Slate, x + 3, y + 17.6f, kInk, "BI-FI 2");
    write(f, Font::Entry, x + 3, y + 28.6f, IM_COL32(190, 12, 12, 255), "ACTION IN HOLLYWOOD");
    f.dl->AddLine(f.at(x + 56, y + 21), f.at(x + 56, y + 35), kInk, 0.35f * f.u);
    f.dl->AddCircleFilled(f.at(x + 65, y + 28), 4.6f * f.u, kRed);
    f.dl->AddTriangleFilled(f.at(x + 63.4f, y + 25.2f), f.at(x + 68, y + 28), f.at(x + 63.4f, y + 30.8f), kCream);
}

} // namespace bifi::platform::look
