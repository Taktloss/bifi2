// Bi-Fi 2 source port – look of the menu: colours, fonts and the drawn film set (clapperboard,
// film strip). All artwork is drawn here, nothing comes from the game. Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <imgui.h>

namespace bifi::platform::look {

inline constexpr ImU32 kCream = IM_COL32(242, 239, 232, 255);
inline constexpr ImU32 kInk = IM_COL32(17, 17, 19, 255);
inline constexpr ImU32 kRed = IM_COL32(224, 16, 16, 255);
inline constexpr ImU32 kDim = IM_COL32(196, 182, 178, 255);
inline constexpr ImU32 kOff = IM_COL32(128, 116, 116, 255);
inline constexpr ImU32 kGood = IM_COL32(134, 226, 142, 255);
inline constexpr ImU32 kBad = IM_COL32(255, 150, 120, 255);
inline constexpr ImU32 kCard = IM_COL32(18, 16, 20, 240);

// Everything is measured in u = 1 % of the content box height. The box is between 4:3 and 16:9
// (width() = 133…178 u) and sits in the middle of the window.
struct Frame {
    ImDrawList* dl = nullptr;
    ImVec2 origin, win_pos, win_size;
    float u = 1;
    float width = 133;
    float text_k = 1; // text and rows a bit larger in very small windows

    ImVec2 at(float x, float y) const { return {origin.x + x * u, origin.y + y * u}; }
};

enum class Font { Slate, Entry, Title, Tab, Text, Small };
float font_size(Font f, float text_k); // in u

// Measures the window; loads the fonts again if their pixel sizes changed. Before NewFrame.
Frame begin_frame(float w, float h);
float text_width(const Frame& f, Font font, const char* s);
// wrap > 0: line width in u. Returns the height in u.
float write(const Frame& f, Font font, float x, float y, ImU32 colour, const char* s, float wrap = 0);
float text_height(const Frame& f, Font font, const char* s, float wrap);

void backdrop(const Frame& f, double seconds, bool dimmed);
void over_game(const Frame& f);
void stripes(const Frame& f, float x, float y, float w, float h, int count);
void slate(const Frame& f, float x, float y);

} // namespace bifi::platform::look
