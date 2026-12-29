// Bi-Fi 2 source port – SDL3 frontend: window, frame display, input to the virtual machine.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/frontend.h"

#include "platform/config.h"
#include "platform/display.h"
#include "platform/input_map.h"
#include "platform/setup_ui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <atomic>
#include <exception>
#include <optional>
#include <stdexcept>
#include <thread>
#include <vector>

namespace bifi::platform {

unsigned pc_scancode(int sc)
{
    // Letters and digits.
    static const unsigned letters[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                         0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                         0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z)
        return letters[sc - SDL_SCANCODE_A];
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9)
        return 0x02 + static_cast<unsigned>(sc - SDL_SCANCODE_1);
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10)
        return 0x3B + static_cast<unsigned>(sc - SDL_SCANCODE_F1);
    switch (sc) {
    case SDL_SCANCODE_0: return 0x0B;
    case SDL_SCANCODE_ESCAPE: return 0x01;
    case SDL_SCANCODE_MINUS: return 0x0C;
    case SDL_SCANCODE_EQUALS: return 0x0D;
    case SDL_SCANCODE_BACKSPACE: return 0x0E;
    case SDL_SCANCODE_TAB: return 0x0F;
    case SDL_SCANCODE_LEFTBRACKET: return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
    case SDL_SCANCODE_RETURN: return 0x1C;
    case SDL_SCANCODE_LCTRL: return 0x1D;
    case SDL_SCANCODE_SEMICOLON: return 0x27;
    case SDL_SCANCODE_APOSTROPHE: return 0x28;
    case SDL_SCANCODE_GRAVE: return 0x29;
    case SDL_SCANCODE_LSHIFT: return 0x2A;
    case SDL_SCANCODE_BACKSLASH: return 0x2B;
    case SDL_SCANCODE_COMMA: return 0x33;
    case SDL_SCANCODE_PERIOD: return 0x34;
    case SDL_SCANCODE_SLASH: return 0x35;
    case SDL_SCANCODE_RSHIFT: return 0x36;
    case SDL_SCANCODE_LALT: return 0x38;
    case SDL_SCANCODE_SPACE: return 0x39;
    case SDL_SCANCODE_F11: return 0x57;
    case SDL_SCANCODE_F12: return 0x58;
    case SDL_SCANCODE_RCTRL: return 0xE01D;
    case SDL_SCANCODE_RALT: return 0xE038;
    case SDL_SCANCODE_HOME: return 0xE047;
    case SDL_SCANCODE_UP: return 0xE048;
    case SDL_SCANCODE_PAGEUP: return 0xE049;
    case SDL_SCANCODE_LEFT: return 0xE04B;
    case SDL_SCANCODE_RIGHT: return 0xE04D;
    case SDL_SCANCODE_END: return 0xE04F;
    case SDL_SCANCODE_DOWN: return 0xE050;
    case SDL_SCANCODE_PAGEDOWN: return 0xE051;
    case SDL_SCANCODE_INSERT: return 0xE052;
    case SDL_SCANCODE_DELETE: return 0xE053;
    default: return 0;
    }
}

bool run_frontend(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                  Display& display, Config& cfg, SetupUi& ui, const FrontendOptions& opt)
{
    SDL_Window* win = display.window();

    // Audio: the logic renders the FM output per frame (virtual time); the stream converts
    // 49716 Hz to the device rate. The frontend clock and the device clock drift apart slowly,
    // so the playback speed follows the queue level within ±0.5 % (not original behaviour).
    SDL_AudioStream* audio = nullptr;
    if (opt.audio) {
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, static_cast<int>(core::OplOut::kRate)};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (audio) {
            machine.set_audio(true);
            SDL_ResumeAudioStreamDevice(audio);
        } else {
            SDL_Log("audio: %s", SDL_GetError());
        }
    }
    std::vector<std::int16_t> samples;
    constexpr int kTargetBytes = static_cast<int>(core::OplOut::kRate) * 4 / 20; // 50 ms

    bool window_closed = false;
    std::exception_ptr error;
    std::atomic<bool> done{false};
    std::thread logic_thread([&] {
        try {
            logic(machine);
        } catch (const core::QuitRequest&) {
        } catch (...) {
            error = std::current_exception();
        }
        done = true;
        machine.quit(); // wakes the frontend if it waits for a frame
    });

    // Mouse: relative motion in window pixels (the game reads mickeys, INT 33h/0Bh) and
    // buttons; the cursor is drawn by the game itself.
    SDL_SetWindowRelativeMouseMode(win, true);
    float rel_x = 0, rel_y = 0;
    auto mouse_scale = [&] { return opt.mouse_scale > 0 ? opt.mouse_scale : cfg.mouse_scale; };
    auto move = [&](float dx_f, float dy_f) {
        rel_x += dx_f;
        rel_y += dy_f;
        const int dx = static_cast<int>(rel_x), dy = static_cast<int>(rel_y);
        rel_x -= static_cast<float>(dx);
        rel_y -= static_cast<float>(dy);
        if (dx || dy)
            machine.push_input({core::InputEvent::Type::MouseMove, dx, dy});
    };
    // Key and game controller mapping (docs/modules/settings.md), rebuilt after changes.
    InputMap map(cfg);
    unsigned map_gen = ui.generation();
    SDL_Gamepad* pad = nullptr;
    auto open_pad = [&] {
        if (pad)
            return;
        int n = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&n);
        if (n > 0)
            pad = SDL_OpenGamepad(ids[0]);
        SDL_free(ids);
    };
    open_pad();
    // A key or button event for the game. A release only reaches the game if it got the press
    // too, and as the same key: nothing pressed in the menu arrives, nothing sticks.
    std::array<unsigned, SDL_SCANCODE_COUNT> key_sent{};
    std::array<bool, 2> mouse_sent{};
    std::array<PadAction, SDL_GAMEPAD_BUTTON_COUNT> pad_sent{};
    auto send_key = [&](unsigned code, bool down) {
        machine.push_input({core::InputEvent::Type::Key, static_cast<int>(code), down});
    };
    auto send_button = [&](int b, bool down) { machine.push_input({core::InputEvent::Type::MouseButton, b, down}); };
    auto to_game = [&](const SDL_Event& ev) {
        if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP) {
            if (ev.key.scancode >= SDL_SCANCODE_COUNT)
                return;
            unsigned& sent = key_sent[static_cast<std::size_t>(ev.key.scancode)];
            if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (const unsigned code = map.key(ev.key.scancode); code && !ev.key.repeat) {
                    send_key(code, true);
                    sent = code;
                }
            } else if (sent) {
                send_key(sent, false);
                sent = 0;
            }
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            // INT 33h button bits: 0 = left, 1 = right
            const int b = ev.button.button == SDL_BUTTON_LEFT ? 0 : ev.button.button == SDL_BUTTON_RIGHT ? 1 : -1;
            if (b < 0)
                return;
            const bool down = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            bool& sent = mouse_sent[static_cast<std::size_t>(b)];
            if (down || sent)
                send_button(b, down);
            sent = down;
        } else if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
            if (ev.gbutton.button >= SDL_GAMEPAD_BUTTON_COUNT)
                return;
            const bool down = ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            PadAction& sent = pad_sent[ev.gbutton.button];
            const PadAction a = !down ? sent : cfg.pad ? map.pad(static_cast<SDL_GamepadButton>(ev.gbutton.button)) : PadAction{};
            if (a.kind == PadAction::MouseLeft || a.kind == PadAction::MouseRight)
                send_button(a.kind == PadAction::MouseLeft ? 0 : 1, down);
            else if (a.kind == PadAction::Key)
                if (unsigned code = pc_scancode(a.key))
                    send_key(code, down);
            sent = down ? a : PadAction{};
        }
    };
    auto is_settings_button = [&](const SDL_Event& ev) {
        return cfg.pad && ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
               map.pad(static_cast<SDL_GamepadButton>(ev.gbutton.button)).kind == PadAction::Settings;
    };
    auto pad_device = [&](const SDL_Event& ev) {
        if (ev.type == SDL_EVENT_GAMEPAD_ADDED) {
            open_pad();
        } else if (ev.type == SDL_EVENT_GAMEPAD_REMOVED && pad && SDL_GetGamepadID(pad) == ev.gdevice.which) {
            SDL_CloseGamepad(pad);
            pad = nullptr;
            open_pad();
        }
    };
    // Setup screen (F12): while it is open, no frame is released (frame_tick), so the logic
    // and the virtual time stand still; the last picture stays under it.
    bool stick_locked = true; // the stick moved the menu: wait until it is let go
    auto open_ui = [&] {
        stick_locked = true;
        ui.open(SetupUi::Mode::InGame);
        SDL_SetWindowRelativeMouseMode(win, false);
    };

    core::Frame frame;
    const int rate = std::max(1, opt.frame_rate);
    const Uint64 period_ns = SDL_NS_PER_SECOND / static_cast<Uint64>(rate);
    Uint64 next = SDL_GetTicksNS();
    while (!done) {
        SDL_Event ev;
        if (ui.is_open()) {
            while (SDL_PollEvent(&ev)) {
                pad_device(ev);
                if (ev.type == SDL_EVENT_QUIT) {
                    window_closed = true;
                    ui.close();
                    machine.quit();
                    continue;
                }
                // keys and buttons released in the setup: also to the game (no stuck key)
                if (ev.type == SDL_EVENT_KEY_UP || ev.type == SDL_EVENT_MOUSE_BUTTON_UP ||
                    ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
                    to_game(ev);
                if (is_settings_button(ev)) {
                    ui.close();
                    continue;
                }
                if (ui.event(ev) == SetupUi::Result::Resume)
                    break;
            }
            if (ui.is_open()) {
                display.draw();
                const auto r = ui.frame();
                SDL_RenderPresent(display.renderer());
                if (r == SetupUi::Result::Quit)
                    machine.quit();
                if (ui.is_open())
                    SDL_Delay(16);
            }
            if (!ui.is_open())
                SDL_SetWindowRelativeMouseMode(win, true);
            next = SDL_GetTicksNS();
            continue;
        }
        if (ui.generation() != map_gen) {
            map = InputMap(cfg);
            map_gen = ui.generation();
        }
        while (SDL_PollEvent(&ev)) {
            pad_device(ev);
            if (ev.type == SDL_EVENT_QUIT) {
                window_closed = true;
                machine.quit();
            } else if ((ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_F12) || is_settings_button(ev)) {
                if (ev.type != SDL_EVENT_KEY_DOWN || !ev.key.repeat) {
                    open_ui();
                    break;
                }
            } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                move(ev.motion.xrel * static_cast<float>(mouse_scale()),
                     ev.motion.yrel * static_cast<float>(mouse_scale()));
            } else {
                to_game(ev);
            }
        }
        if (ui.is_open())
            continue;
        // Left stick: mouse motion (dead zone 20 %, quadratic), speed per 60 Hz frame.
        if (pad && cfg.pad) {
            auto axis = [&](SDL_GamepadAxis a) {
                const float v = static_cast<float>(SDL_GetGamepadAxis(pad, a)) / 32767.0f;
                const float m = std::max(0.0f, (std::abs(v) - 0.2f) / 0.8f);
                return std::copysign(std::min(1.0f, m * m), v);
            };
            const float f = static_cast<float>(cfg.pad_speed * mouse_scale() * 60.0 / rate);
            const float ax = axis(SDL_GAMEPAD_AXIS_LEFTX), ay = axis(SDL_GAMEPAD_AXIS_LEFTY);
            if (ax == 0 && ay == 0)
                stick_locked = false;
            else if (!stick_locked)
                move(ax * f, ay * f);
        }
        if (!machine.wait_frame(frame))
            break;
        if (audio) {
            samples.clear();
            machine.take_audio(samples);
            const int queued = SDL_GetAudioStreamQueued(audio);
            if (queued > 6 * kTargetBytes) // stalled (e.g. window moved): drop the backlog
                SDL_ClearAudioStream(audio);
            const float err = static_cast<float>(queued - kTargetBytes) / static_cast<float>(kTargetBytes);
            SDL_SetAudioStreamFrequencyRatio(audio, std::clamp(1.0f + 0.005f * err, 0.995f, 1.005f));
            if (!samples.empty())
                SDL_PutAudioStreamData(audio, samples.data(), static_cast<int>(samples.size() * sizeof(std::int16_t)));
        }
        display.upload(frame);
        display.draw();
        SDL_RenderPresent(display.renderer()); // with VSync: waits for the display
        machine.frame_tick(); // only now may the logic run the next frame period
        if (!opt.vsync) {
            next += period_ns;
            Uint64 now = SDL_GetTicksNS();
            if (next > now)
                SDL_DelayNS(next - now);
            else
                next = now; // fell behind: do not try to catch up
        }
    }
    machine.quit();
    logic_thread.join();
    if (pad)
        SDL_CloseGamepad(pad);
    if (audio)
        SDL_DestroyAudioStream(audio);
    SDL_SetWindowRelativeMouseMode(win, false);
    if (ui.is_open())
        ui.close();
    if (error)
        std::rethrow_exception(error);
    return !window_closed;
}

core::Frame capture_frame(core::Machine& machine, const std::function<void(core::Machine&)>& logic,
                          unsigned frame_index, std::vector<std::int16_t>* audio)
{
    if (audio)
        machine.set_audio(true);
    std::exception_ptr error;
    std::thread logic_thread([&] {
        try {
            logic(machine);
        } catch (const core::QuitRequest&) {
        } catch (...) {
            error = std::current_exception();
        }
        machine.quit();
    });
    core::Frame frame, next;
    bool ok = true;
    bool any = false;
    for (unsigned i = 0; (frame_index == kFrameEnd || i <= frame_index) && ok; ++i) {
        ok = machine.wait_frame(next);
        if (!ok)
            break;
        frame = next;
        any = true;
        if (audio)
            machine.take_audio(*audio);
        if (i < frame_index)
            machine.frame_tick();
    }
    if (frame_index == kFrameEnd && any)
        ok = true;
    machine.quit();
    logic_thread.join();
    if (error)
        std::rethrow_exception(error);
    if (!ok)
        throw std::runtime_error("logic ended before the requested frame");
    return frame;
}

bool save_frame_bmp(const core::Frame& f, const char* path)
{
    SDL_Surface* surf = SDL_CreateSurface(320, 200, SDL_PIXELFORMAT_XRGB8888);
    if (!surf)
        return false;
    auto up = [](std::uint8_t v) { return static_cast<std::uint32_t>(((v & 63) << 2) | ((v & 63) >> 4)); };
    for (int y = 0; y < 200; ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(surf->pixels) + y * surf->pitch);
        for (int x = 0; x < 320; ++x) {
            const std::uint8_t* c = &f.dac[f.vga[static_cast<std::size_t>(y * 320 + x)] * 3u];
            row[x] = up(c[0]) << 16 | up(c[1]) << 8 | up(c[2]);
        }
    }
    bool ok = SDL_SaveBMP(surf, path);
    SDL_DestroySurface(surf);
    return ok;
}

} // namespace bifi::platform

namespace bifi::platform {

bool save_wav(const std::vector<std::int16_t>& samples, unsigned rate, const char* path)
{
    SDL_IOStream* io = SDL_IOFromFile(path, "wb");
    if (!io)
        return false;
    const auto data = static_cast<Uint32>(samples.size() * 2);
    bool ok = SDL_WriteIO(io, "RIFF", 4) == 4 && SDL_WriteU32LE(io, 36 + data) && SDL_WriteIO(io, "WAVEfmt ", 8) == 8 &&
              SDL_WriteU32LE(io, 16) && SDL_WriteU16LE(io, 1) && SDL_WriteU16LE(io, 2) && SDL_WriteU32LE(io, rate) &&
              SDL_WriteU32LE(io, rate * 4) && SDL_WriteU16LE(io, 4) && SDL_WriteU16LE(io, 16) &&
              SDL_WriteIO(io, "data", 4) == 4 && SDL_WriteU32LE(io, data);
    for (std::int16_t v : samples)
        ok = ok && SDL_WriteS16LE(io, v);
    return SDL_CloseIO(io) && ok;
}

} // namespace bifi::platform
