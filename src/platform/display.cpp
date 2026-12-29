// Bi-Fi 2 source port – window and presentation of the game picture (not original).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/display.h"

#include "platform/config.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace bifi::platform {

namespace {
constexpr int kW = 320, kH = 200;
}

Display::Display(const Config& cfg, const std::string& title, bool in_game) : in_game_(in_game)
{
    const SDL_Point size = window_size(cfg);
    if (!SDL_CreateWindowAndRenderer(title.c_str(), size.x, size.y,
                                     SDL_WINDOW_RESIZABLE, &win_, &ren_))
        throw std::runtime_error(std::string("window: ") + SDL_GetError());
    SDL_SetRenderVSync(ren_, 0);
    tex_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, kW, kH);
    if (!tex_)
        throw std::runtime_error(std::string("texture: ") + SDL_GetError());
    apply(cfg, false);
}

Display::~Display()
{
    for (SDL_Texture* t : {tube_, glow_, smooth_, pre_, tex_})
        if (t)
            SDL_DestroyTexture(t);
    if (ren_)
        SDL_DestroyRenderer(ren_);
    if (win_)
        SDL_DestroyWindow(win_);
}

// The menu before the game needs some room for its text.
SDL_Point Display::window_size(const Config& cfg) const
{
    const int k = in_game_ ? cfg.scale : std::max(cfg.scale, 2);
    return {kW * k, kH * k * 6 / 5};
}

void Display::apply(const Config& cfg, bool resize)
{
    aspect_ = cfg.aspect;
    integer_ = cfg.integer_scale;
    scanlines_ = cfg.scanlines;
    const bool other_filter = filter_ != cfg.filter;
    filter_ = cfg.filter;
    SDL_SetTextureScaleMode(tex_, filter_ == Config::kSoft ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    if (other_filter && have_)
        refresh();
    const bool want = cfg.fullscreen && in_game_;
    const bool fs = (SDL_GetWindowFlags(win_) & SDL_WINDOW_FULLSCREEN) != 0;
    if (fs != want)
        SDL_SetWindowFullscreen(win_, want);
    if (resize && !want) {
        const SDL_Point size = window_size(cfg);
        SDL_SetWindowSize(win_, size.x, size.y);
    }
}

void Display::set_in_game(const Config& cfg, bool in_game)
{
    if (in_game_ == in_game)
        return;
    in_game_ = in_game;
    // Only the smallest window size differs; otherwise a window sized by hand stays as it is.
    apply(cfg, cfg.scale < 2);
}

bool Display::set_vsync(bool on)
{
    return SDL_SetRenderVSync(ren_, on ? 1 : 0);
}

int Display::display_rate() const
{
    const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win_));
    return m && m->refresh_rate > 0 ? static_cast<int>(std::lround(m->refresh_rate)) : 0;
}

void Display::upload(const core::Frame& f)
{
    last_ = f;
    have_ = true;
    refresh();
}

void Display::refresh()
{
    auto up = [](std::uint8_t v) { return static_cast<std::uint32_t>(((v & 63) << 2) | ((v & 63) >> 4)); };
    std::array<std::uint32_t, 256> palette;
    for (std::size_t i = 0; i < 256; ++i)
        palette[i] = up(last_.dac[i * 3]) << 16 | up(last_.dac[i * 3 + 1]) << 8 | up(last_.dac[i * 3 + 2]);

    if (filter_ == Config::kSmooth) {
        if (!smooth_) {
            smooth_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
                                        kW * Smoother::kScale, kH * Smoother::kScale);
            if (smooth_)
                SDL_SetTextureScaleMode(smooth_, SDL_SCALEMODE_LINEAR);
        }
        if (smooth_) {
            const auto& big = smoother_.run(last_.vga, kW, kH, palette);
            SDL_UpdateTexture(smooth_, nullptr, big.data(), kW * Smoother::kScale * 4);
        }
    }
    void* pixels;
    int pitch;
    if (!SDL_LockTexture(tex_, nullptr, &pixels, &pitch))
        return;
    for (int y = 0; y < kH; ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(pixels) + y * pitch);
        for (int x = 0; x < kW; ++x)
            row[x] = palette[last_.vga[static_cast<std::size_t>(y * kW + x)]];
    }
    SDL_UnlockTexture(tex_);
}

// Centered target rectangle: 4:3 = 320x240 units (pixel aspect 5:6), square = 320x200.
SDL_FRect Display::dest_rect() const
{
    int ow = 0, oh = 0;
    SDL_GetCurrentRenderOutputSize(ren_, &ow, &oh);
    const double ar = aspect_ == 0 ? 1.2 : 1.0; // height factor per source row
    const double fit = std::min(ow / double(kW), oh / (kH * ar));
    double w, h;
    if (integer_ && fit >= 1) {
        const double s = std::floor(fit);
        w = kW * s;
        h = std::floor(kH * s * ar);
    } else {
        w = kW * fit;
        h = kH * ar * fit;
    }
    return {static_cast<float>(std::floor((ow - w) / 2)), static_cast<float>(std::floor((oh - h) / 2)),
            static_cast<float>(w), static_cast<float>(h)};
}

void Display::draw()
{
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
    if (!have_)
        return;
    const SDL_FRect d = dest_rect();
    if (filter_ == Config::kSmooth && smooth_) {
        SDL_RenderTexture(ren_, smooth_, nullptr, &d);
    } else if (filter_ == Config::kEven) {
        // nearest to an integer multiple >= the target, then bilinear down
        const int pw = kW * std::max(1, static_cast<int>(std::ceil(d.w / kW)));
        const int ph = kH * std::max(1, static_cast<int>(std::ceil(d.h / kH)));
        if (!pre_ || pw != pre_w_ || ph != pre_h_) {
            if (pre_)
                SDL_DestroyTexture(pre_);
            pre_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, pw, ph);
            pre_w_ = pw;
            pre_h_ = ph;
            if (pre_)
                SDL_SetTextureScaleMode(pre_, SDL_SCALEMODE_LINEAR);
        }
        if (pre_) {
            SDL_SetRenderTarget(ren_, pre_);
            SDL_RenderTexture(ren_, tex_, nullptr, nullptr);
            SDL_SetRenderTarget(ren_, nullptr);
            SDL_RenderTexture(ren_, pre_, nullptr, &d);
        } else {
            SDL_RenderTexture(ren_, tex_, nullptr, &d);
        }
    } else {
        SDL_RenderTexture(ren_, tex_, nullptr, &d);
    }
    if (scanlines_ > 0)
        draw_tube(d);
}

// Picture tube: bright parts glow a little, dark gaps between the picture lines and fine
// red/green/blue stripes. Works without shaders on every SDL renderer.
void Display::draw_tube(const SDL_FRect& d)
{
    const int w = static_cast<int>(d.w), h = static_cast<int>(d.h);
    if (w < 1 || h < 1)
        return;
    const double strength = scanlines_ / 100.0;
    if (!glow_) {
        glow_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, kW / 2, kH / 2);
        if (glow_) {
            SDL_SetTextureScaleMode(glow_, SDL_SCALEMODE_LINEAR);
            SDL_SetTextureBlendMode(glow_, SDL_BLENDMODE_ADD);
        }
    }
    if (glow_) {
        SDL_SetRenderTarget(ren_, glow_);
        SDL_SetTextureScaleMode(tex_, SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(ren_, tex_, nullptr, nullptr);
        SDL_SetTextureScaleMode(tex_, filter_ == Config::kSoft ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_SetRenderTarget(ren_, nullptr);
        SDL_SetTextureAlphaMod(glow_, static_cast<Uint8>(110 * strength));
        SDL_RenderTexture(ren_, glow_, nullptr, &d);
    }
    if (!tube_ || w != tube_w_ || h != tube_h_ || scanlines_ != tube_strength_) {
        if (tube_ && (w != tube_w_ || h != tube_h_)) {
            SDL_DestroyTexture(tube_);
            tube_ = nullptr;
        }
        if (!tube_)
            tube_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
        if (!tube_)
            return;
        tube_w_ = w;
        tube_h_ = h;
        tube_strength_ = scanlines_;
        SDL_SetTextureBlendMode(tube_, SDL_BLENDMODE_MOD);
        // Too few window pixels per picture line or column: weaker, otherwise beats appear.
        const double per_line = static_cast<double>(h) / kH, per_column = static_cast<double>(w) / kW;
        const double lines = 0.55 * strength * std::clamp(per_line - 1.0, 0.0, 1.0);
        const double stripes = 0.14 * strength * std::clamp(per_column - 1.5, 0.0, 1.0);
        const double turn = 2 * 3.14159265358979 / per_line;
        std::vector<std::uint32_t> px(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
        for (int y = 0; y < h; ++y) {
            // mean of (1 + cos) / 2 over this window line: 1 between two picture lines
            const double gap = 0.5 + 0.5 * (std::sin(turn * (y + 1)) - std::sin(turn * y)) / turn;
            const double light = 1 - lines * gap;
            std::uint32_t triple[3];
            for (int k = 0; k < 3; ++k) {
                auto part = [&](int c) {
                    return static_cast<std::uint32_t>(std::lround(255 * light * (k == c ? 1.0 : 1.0 - stripes)));
                };
                triple[k] = part(0) << 16 | part(1) << 8 | part(2);
            }
            std::uint32_t* row = px.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(w);
            for (int x = 0; x < w; ++x)
                row[x] = triple[x % 3];
        }
        SDL_UpdateTexture(tube_, nullptr, px.data(), w * 4);
    }
    SDL_RenderTexture(ren_, tube_, nullptr, &d);
}

} // namespace bifi::platform
