// Bi-Fi 2 source port – menu pages made of rows.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/menu.h"

#include <algorithm>
#include <cmath>

namespace bifi::platform {

namespace {

using look::Font;

constexpr float kLeft = 6;           // page margin
constexpr float kSliderW = 34;       // slider track
constexpr float kRightPad = 3;

float row_height(const MenuRow& r, const look::Frame& f, float w)
{
    switch (r.kind) {
    case MenuRow::Entry: return 10.4f;
    case MenuRow::Text: return look::text_height(f, Font::Small, r.label.c_str(), w - 8) + 2.2f;
    default: return 7.0f * f.text_k;
    }
}

// Too long (paths): shorten at the front, the end matters.
std::string fit(const look::Frame& f, Font font, std::string s, float max)
{
    if (look::text_width(f, font, s.c_str()) <= max)
        return s;
    while (!s.empty() && look::text_width(f, font, ("…" + s).c_str()) > max) {
        std::size_t n = 1;
        while (n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80)
            ++n;
        s.erase(0, n);
    }
    return "…" + s;
}

void arrow(const look::Frame& f, float x, float y, float size, int dir, ImU32 c)
{
    const float d = size * static_cast<float>(dir);
    if (dir < 0)
        f.dl->AddTriangleFilled(f.at(x + d, y), f.at(x, y - size), f.at(x, y + size), c);
    else
        f.dl->AddTriangleFilled(f.at(x + d, y), f.at(x, y + size), f.at(x, y - size), c);
}

const char* button_name(SDL_Gamepad* pad, SDL_GamepadButton b)
{
    switch (pad ? SDL_GetGamepadButtonLabel(pad, b) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Kreuz";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Kreis";
    default: return b == SDL_GAMEPAD_BUTTON_SOUTH ? "A" : "B";
    }
}

} // namespace

Menu::~Menu()
{
    if (pad_)
        SDL_CloseGamepad(pad_);
}

void Menu::open_pad()
{
    if (pad_ && SDL_GamepadConnected(pad_))
        return;
    if (pad_)
        SDL_CloseGamepad(pad_);
    pad_ = nullptr;
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    if (n > 0)
        pad_ = SDL_OpenGamepad(ids[0]);
    SDL_free(ids);
}

void Menu::reset()
{
    queue_.clear();
    dragging_ = -1;
    held_ = 0;
    mouse_known_ = false;
}

void Menu::push(Act a, Device d)
{
    device_ = d;
    queue_.push_back({a, mouse_x_, mouse_y_});
}

void Menu::event(const SDL_Event& ev)
{
    switch (ev.type) {
    case SDL_EVENT_KEY_DOWN: {
        const bool again = ev.key.repeat;
        if (ev.key.mod & (SDL_KMOD_ALT | SDL_KMOD_CTRL | SDL_KMOD_GUI))
            break;
        switch (ev.key.scancode) {
        case SDL_SCANCODE_UP: push(Act::Up, Device::Keyboard); break;
        case SDL_SCANCODE_DOWN: push(Act::Down, Device::Keyboard); break;
        case SDL_SCANCODE_LEFT: push(Act::Left, Device::Keyboard); break;
        case SDL_SCANCODE_RIGHT: push(Act::Right, Device::Keyboard); break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            if (!again)
                push(Act::Accept, Device::Keyboard);
            break;
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_BACKSPACE:
            if (!again)
                push(Act::Back, Device::Keyboard);
            break;
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_PAGEUP:
            if (!again)
                push(Act::PrevTab, Device::Keyboard);
            break;
        case SDL_SCANCODE_E:
        case SDL_SCANCODE_PAGEDOWN:
            if (!again)
                push(Act::NextTab, Device::Keyboard);
            break;
        default: break;
        }
        break;
    }
    case SDL_EVENT_MOUSE_MOTION:
        // Some systems report a resting mouse; only a real movement takes over.
        if (ev.motion.x == mouse_x_ && ev.motion.y == mouse_y_)
            break;
        mouse_x_ = ev.motion.x;
        mouse_y_ = ev.motion.y;
        // The first report after opening only tells where the resting mouse is.
        if (!std::exchange(mouse_known_, true))
            break;
        push(Act::Move, Device::Mouse);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        mouse_x_ = ev.button.x;
        mouse_y_ = ev.button.y;
        mouse_known_ = true;
        if (ev.button.button == SDL_BUTTON_LEFT)
            push(Act::Click, Device::Mouse);
        else if (ev.button.button == SDL_BUTTON_RIGHT)
            push(Act::Back, Device::Mouse);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (ev.button.button == SDL_BUTTON_LEFT)
            queue_.push_back({Act::Release});
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        device_ = Device::Mouse;
        queue_.push_back({Act::Wheel, 0, ev.wheel.y});
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        held_ = 0;
        open_pad();
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        Act dir;
        switch (ev.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: dir = Act::Up; break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: dir = Act::Down; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: dir = Act::Left; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: dir = Act::Right; break;
        default:
            if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
                return;
            switch (ev.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_SOUTH: push(Act::Accept, Device::Pad); break;
            case SDL_GAMEPAD_BUTTON_EAST: push(Act::Back, Device::Pad); break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: push(Act::PrevTab, Device::Pad); break;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: push(Act::NextTab, Device::Pad); break;
            default: break;
            }
            return;
        }
        if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
            push(dir, Device::Pad);
            held_ = static_cast<int>(dir) + 1;
            held_stick_ = false;
            repeat_at_ = SDL_GetTicks() + 400;
        } else if (!held_stick_ && held_ == static_cast<int>(dir) + 1) {
            held_ = 0;
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const bool horizontal = ev.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
        if (!horizontal && ev.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY)
            break;
        const Act neg = horizontal ? Act::Left : Act::Up, pos = horizontal ? Act::Right : Act::Down;
        const int v = ev.gaxis.value;
        const bool mine = held_ && held_stick_ && (held_ == static_cast<int>(neg) + 1 || held_ == static_cast<int>(pos) + 1);
        if (std::abs(v) > 20000 && !held_) {
            const Act a = v < 0 ? neg : pos;
            push(a, Device::Pad);
            held_ = static_cast<int>(a) + 1;
            held_stick_ = true;
            repeat_at_ = SDL_GetTicks() + 400;
        } else if (std::abs(v) < 12000 && mine) {
            held_ = 0;
        }
        break;
    }
    default: break;
    }
}

void Menu::repeat_pad()
{
    const Uint64 now = SDL_GetTicks();
    if (held_ && now >= repeat_at_) {
        push(static_cast<Act>(held_ - 1), Device::Pad);
        repeat_at_ = now + 90;
    }
}

void Menu::draw_row(const look::Frame& f, const MenuRow& r, const Box& b, bool marked)
{
    const float k = f.text_k;
    if (r.kind == MenuRow::Text) {
        const ImU32 c = r.tone == MenuRow::Good ? look::kGood : r.tone == MenuRow::Bad ? look::kBad : look::kDim;
        look::write(f, Font::Small, b.x + 4, b.y + 1, c, r.label.c_str(), b.w - 8);
        return;
    }
    if (r.kind == MenuRow::Entry) {
        if (marked) {
            f.dl->AddRectFilled(f.at(b.x, b.y + 0.8f), f.at(b.x + b.w, b.y + b.h - 0.8f), look::kCream);
            look::stripes(f, b.x, b.y + 0.8f, 6.4f, b.h - 1.6f, 1);
        }
        const float ty = b.y + (b.h - look::text_height(f, Font::Entry, "X", 0)) / 2;
        look::write(f, Font::Entry, b.x + 9, ty, !r.enabled ? look::kOff : marked ? look::kInk : look::kCream, r.label.c_str());
        return;
    }
    if (marked) {
        f.dl->AddRectFilled(f.at(b.x, b.y + 0.3f), f.at(b.x + b.w, b.y + b.h - 0.3f), look::kCream);
        f.dl->AddRectFilled(f.at(b.x, b.y + 0.3f), f.at(b.x + 1.2f, b.y + b.h - 0.3f), look::kRed);
    }
    const ImU32 c = !r.enabled ? look::kOff : marked ? look::kInk : look::kCream;
    const float mid = b.y + b.h / 2, ty = mid - look::text_height(f, Font::Text, "X", 0) / 2;
    const float right = b.x + b.w - kRightPad;
    const bool arrows = r.kind != MenuRow::Action;
    const float end = arrows ? right - 2.6f * k : right;
    const std::string label = fit(f, Font::Text, r.label, r.value.empty() ? b.w - 8 : b.w * 0.62f);
    look::write(f, Font::Text, b.x + 4, ty, c, label.c_str());
    float room = end - (b.x + 4) - look::text_width(f, Font::Text, label.c_str()) - 5;
    if (r.kind == MenuRow::Slider) {
        const float x = right - kSliderW, w = look::text_width(f, Font::Text, r.value.c_str());
        look::write(f, Font::Text, x - 3 - w, ty, c, r.value.c_str());
        f.dl->AddRectFilled(f.at(x, mid - 0.6f), f.at(right, mid + 0.6f), marked ? IM_COL32(170, 162, 154, 255) : IM_COL32(84, 76, 80, 255));
        const float knob = x + std::clamp(r.fraction, 0.0f, 1.0f) * kSliderW;
        f.dl->AddRectFilled(f.at(x, mid - 0.6f), f.at(knob, mid + 0.6f), r.enabled ? look::kRed : look::kOff);
        f.dl->AddRectFilled(f.at(knob - 0.8f, mid - 1.8f), f.at(knob + 0.8f, mid + 1.8f), c);
        return;
    }
    if (arrows)
        room -= 3 * k;
    const std::string value = fit(f, Font::Text, r.value, room);
    const float w = look::text_width(f, Font::Text, value.c_str());
    look::write(f, Font::Text, end - w, ty, c, value.c_str());
    if (arrows && r.enabled) {
        arrow(f, right - 1.1f * k, mid, 1.1f * k, 1, marked ? look::kRed : look::kDim);
        arrow(f, end - w - 1.5f * k, mid, 1.1f * k, -1, marked ? look::kRed : look::kDim);
    }
}

void Menu::draw_hints(const look::Frame& f, const MenuPage& page, const MenuRow* row)
{
    std::vector<std::pair<std::string, std::string>> hints;
    const bool changes = row && row->step;
    if (device_ == Device::Mouse) {
        hints = {{"Klick", row ? row->accept_hint : "Auswählen"}};
        if (page.can_go_back)
            hints.emplace_back("Rechtsklick", "Zurück");
    } else {
        const bool pad = device_ == Device::Pad;
        if (page.tabs.size() > 1)
            hints.emplace_back(pad ? "LB RB" : "Q E", "Seite");
        if (changes)
            hints.emplace_back("<>", "Ändern");
        if (row && row->accept)
            hints.emplace_back(pad ? button_name(pad_, SDL_GAMEPAD_BUTTON_SOUTH) : "Enter", row->accept_hint);
        if (page.can_go_back)
            hints.emplace_back(pad ? button_name(pad_, SDL_GAMEPAD_BUTTON_EAST) : "Esc", "Zurück");
    }
    const float y = 92.6f, h = 4.2f * f.text_k;
    const float th = look::text_height(f, Font::Small, "X", 0);
    float x = f.width - kLeft;
    for (auto it = hints.rbegin(); it != hints.rend(); ++it) {
        x -= look::text_width(f, Font::Small, it->second.c_str());
        look::write(f, Font::Small, x, y + (h - th) / 2, look::kCream, it->second.c_str());
        const bool icon = it->first == "<>";
        const float w = (icon ? 4.4f * f.text_k : look::text_width(f, Font::Small, it->first.c_str())) + 2.4f;
        x -= w + 1.2f;
        f.dl->AddRectFilled(f.at(x, y), f.at(x + w, y + h), look::kInk, 0.7f * f.u);
        f.dl->AddRect(f.at(x, y), f.at(x + w, y + h), look::kDim, 0.7f * f.u, 0, std::max(1.0f, 0.18f * f.u));
        if (icon) {
            arrow(f, x + w / 2 - 0.8f, y + h / 2, 1.1f, -1, look::kCream);
            arrow(f, x + w / 2 + 0.8f, y + h / 2, 1.1f, 1, look::kCream);
        } else {
            look::write(f, Font::Small, x + 1.2f, y + (h - th) / 2, look::kCream, it->first.c_str());
        }
        x -= 2.6f;
    }
    if (!page.status.empty()) {
        const std::string s = fit(f, Font::Small, page.status, x - kLeft - 2);
        look::write(f, Font::Small, kLeft, y + (h - th) / 2, look::kDim, s.c_str());
    }
}

bool Menu::frame(const look::Frame& f, const MenuPage& page, double seconds)
{
    repeat_pad();
    if (page_ != page.id) {
        page_ = page.id;
        dragging_ = -1;
    }
    Mark& mark = marks_[page.id];
    const int n = static_cast<int>(page.rows.size());
    auto usable = [&](int i) {
        return i >= 0 && i < n && page.rows[static_cast<std::size_t>(i)].enabled &&
               page.rows[static_cast<std::size_t>(i)].kind != MenuRow::Text;
    };

    // Layout
    const bool home = page.title.empty();
    const float full = f.width - 2 * kLeft;
    const bool tabs = page.tabs.size() > 1;
    Box area{kLeft, 0, full, 0};
    if (home) {
        area = {kLeft, 47, 74, 43};
    } else {
        area.y = tabs ? 26.5f : 19.5f;
        area.h = 80 - area.y;
    }
    const Box list = home ? area : Box{area.x + 1, area.y + 1, area.w - 2, area.h - 2};
    std::vector<float> top(static_cast<std::size_t>(n) + 1, 0.0f);
    for (int i = 0; i < n; ++i)
        top[static_cast<std::size_t>(i) + 1] = top[static_cast<std::size_t>(i)] + row_height(page.rows[static_cast<std::size_t>(i)], f, list.w);
    const float total = top.back(), max_scroll = std::max(0.0f, total - list.h);
    const bool scrolls = max_scroll > 0.05f;
    const float row_w = list.w - (scrolls ? 2.4f : 0.0f);
    auto box_of = [&](int i) {
        const auto k = static_cast<std::size_t>(i);
        return Box{list.x, list.y + top[k] - mark.scroll, row_w, top[k + 1] - top[k]};
    };
    auto show_mark = [&] {
        const auto k = static_cast<std::size_t>(mark.row);
        // Text above the first row belongs to it.
        const bool first = std::none_of(page.rows.begin(), page.rows.begin() + mark.row,
                                        [](const MenuRow& r) { return r.enabled && r.kind != MenuRow::Text; });
        const float low = top[k + 1] - list.h;
        mark.scroll = std::clamp(mark.scroll, low, std::max(low, first ? 0.0f : top[k]));
    };
    auto step_mark = [&](int dir) {
        for (int i = 0, r = mark.row; i < n; ++i) {
            r = (r + dir + n) % n;
            if (usable(r)) {
                mark.row = r;
                show_mark();
                return;
            }
        }
    };
    if (n > 0) {
        mark.row = std::clamp(mark.row, 0, n - 1);
        if (!usable(mark.row))
            step_mark(1);
        if (device_ != Device::Mouse)
            show_mark();
    }
    mark.scroll = std::clamp(mark.scroll, 0.0f, max_scroll);

    std::vector<Box> tab_boxes;
    if (tabs) {
        float x = kLeft;
        for (const auto& t : page.tabs) {
            const float w = look::text_width(f, Font::Tab, t.c_str()) + 6;
            tab_boxes.push_back({x, 17.4f, w, 6.6f});
            x += w + 1;
        }
    }

    // Input: in order, up to the first one that changes something.
    std::function<void()> todo;
    bool back = false;
    auto hovered = [&](float x, float y) {
        if (list.hit(x, y))
            for (int i = 0; i < n; ++i)
                if (usable(i) && box_of(i).hit(x, y))
                    return i;
        return -1;
    };
    auto slide_to = [&](int row, float x) {
        const auto& r = page.rows[static_cast<std::size_t>(row)];
        const float from = list.x + row_w - kRightPad - kSliderW;
        todo = [fn = r.slide, v = std::clamp((x - from) / kSliderW, 0.0f, 1.0f)] { fn(v); };
    };
    while (!queue_.empty() && !todo && !back) {
        const Input in = queue_.front();
        queue_.pop_front();
        const float x = (in.x - f.origin.x) / f.u, y = (in.y - f.origin.y) / f.u;
        const MenuRow* row = usable(mark.row) ? &page.rows[static_cast<std::size_t>(mark.row)] : nullptr;
        switch (in.act) {
        case Act::Up: step_mark(-1); break;
        case Act::Down: step_mark(1); break;
        case Act::Left:
        case Act::Right:
            if (row && row->step)
                todo = [fn = row->step, d = in.act == Act::Left ? -1 : 1] { fn(d); };
            break;
        case Act::Accept:
            if (row && row->accept)
                todo = row->accept;
            break;
        case Act::Back: back = true; break;
        case Act::PrevTab:
        case Act::NextTab:
            if (tabs) {
                const int count = static_cast<int>(page.tabs.size());
                todo = [fn = page.on_tab, t = (page.tab + (in.act == Act::NextTab ? 1 : count - 1)) % count] { fn(t); };
            }
            break;
        case Act::Move:
            if (dragging_ >= 0) {
                // Only the latest position counts.
                if (dragging_ < n && (queue_.empty() || queue_.front().act != Act::Move))
                    slide_to(dragging_, x);
            } else if (const int i = hovered(x, y); i >= 0) {
                mark.row = i;
            }
            break;
        case Act::Click: {
            for (std::size_t t = 0; t < tab_boxes.size(); ++t)
                if (tab_boxes[t].hit(x, y))
                    todo = [fn = page.on_tab, t] { fn(static_cast<int>(t)); };
            const int i = todo ? -1 : hovered(x, y);
            if (i < 0)
                break;
            mark.row = i;
            const MenuRow& r = page.rows[static_cast<std::size_t>(i)];
            const float right = list.x + row_w - kRightPad;
            if (r.kind == MenuRow::Slider) {
                if (x >= right - kSliderW - 1.5f) {
                    dragging_ = i;
                    slide_to(i, x);
                }
            } else if (r.kind == MenuRow::Choice && r.step) {
                // Arrows step, everything else is "take".
                const float k = f.text_k, w = look::text_width(f, Font::Text, r.value.c_str());
                const float left = right - 2.6f * k - w - 2.6f * k;
                if (x >= right - 3 * k)
                    todo = [fn = r.step] { fn(1); };
                else if (x >= left - 1.5f * k && x <= left + 2.4f * k)
                    todo = [fn = r.step] { fn(-1); };
                else if (r.accept)
                    todo = r.accept;
            } else if (r.accept) {
                todo = r.accept;
            }
            break;
        }
        case Act::Release: dragging_ = -1; break;
        case Act::Wheel:
            mark.scroll = std::clamp(mark.scroll - in.y * 7, 0.0f, max_scroll);
            if (const int i = hovered((mouse_x_ - f.origin.x) / f.u, (mouse_y_ - f.origin.y) / f.u); i >= 0)
                mark.row = i;
            break;
        }
    }

    // Drawing
    if (page.over_game)
        look::over_game(f);
    else
        look::backdrop(f, seconds, !home);
    const MenuRow* marked = usable(mark.row) ? &page.rows[static_cast<std::size_t>(mark.row)] : nullptr;
    marked_label_ = marked ? marked->label : "";
    if (home) {
        look::slate(f, kLeft, 3);
    } else {
        look::write(f, Font::Title, kLeft, 7.2f, look::kCream, page.title.c_str());
        for (std::size_t t = 0; t < tab_boxes.size(); ++t) {
            const Box& b = tab_boxes[t];
            const bool on = static_cast<int>(t) == page.tab;
            f.dl->AddRectFilled(f.at(b.x, b.y), f.at(b.x + b.w, b.y + b.h), on ? look::kCream : look::kInk);
            look::write(f, Font::Tab, b.x + 3, b.y + (b.h - look::text_height(f, Font::Tab, "X", 0)) / 2, on ? look::kInk : look::kCream, page.tabs[t].c_str());
        }
        look::stripes(f, area.x, area.y - 2.5f, area.w, 2.5f, static_cast<int>(area.w / 6));
        f.dl->AddRectFilled(f.at(area.x, area.y), f.at(area.x + area.w, area.y + area.h), look::kCard);
    }
    f.dl->PushClipRect(f.at(list.x, list.y), f.at(list.x + list.w, list.y + list.h), true);
    for (int i = 0; i < n; ++i) {
        const Box b = box_of(i);
        if (b.y + b.h > list.y && b.y < list.y + list.h)
            draw_row(f, page.rows[static_cast<std::size_t>(i)], b, marked && i == mark.row);
    }
    f.dl->PopClipRect();
    if (scrolls) {
        const float x = list.x + list.w - 1.2f, len = list.h * list.h / total;
        const float y = list.y + (list.h - len) * mark.scroll / max_scroll;
        f.dl->AddRectFilled(f.at(x, list.y), f.at(x + 0.9f, list.y + list.h), IM_COL32(70, 62, 66, 255));
        f.dl->AddRectFilled(f.at(x, y), f.at(x + 0.9f, y + len), look::kCream);
    }
    const std::string& note = !page.message.empty() ? page.message : marked ? marked->help : page.message;
    if (!note.empty() && !home)
        look::write(f, Font::Small, kLeft, 81.5f, page.message.empty() ? look::kCream : look::kBad, note.c_str(), full);
    draw_hints(f, page, marked);

    if (todo)
        todo(); // may change everything the page was built from
    return back;
}

} // namespace bifi::platform
