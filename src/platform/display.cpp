// Bi-Fi 2 source port – window and presentation of the game picture (not original).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/display.h"

#include "platform/config.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace bifi::platform {

namespace {
constexpr int kW = 320, kH = 200;
}

Display::Display(const Config& cfg, const std::string& title)
{
    if (!SDL_CreateWindowAndRenderer(title.c_str(), kW * cfg.scale, kH * cfg.scale * 6 / 5,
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
    if (pre_)
        SDL_DestroyTexture(pre_);
    if (tex_)
        SDL_DestroyTexture(tex_);
    if (ren_)
        SDL_DestroyRenderer(ren_);
    if (win_)
        SDL_DestroyWindow(win_);
}

void Display::apply(const Config& cfg, bool resize)
{
    aspect_ = cfg.aspect;
    integer_ = cfg.integer_scale;
    filter_ = cfg.filter;
    scanlines_ = cfg.scanlines;
    SDL_SetTextureScaleMode(tex_, filter_ == 1 ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    const bool fs = (SDL_GetWindowFlags(win_) & SDL_WINDOW_FULLSCREEN) != 0;
    if (fs != cfg.fullscreen)
        SDL_SetWindowFullscreen(win_, cfg.fullscreen);
    if (resize && !cfg.fullscreen)
        SDL_SetWindowSize(win_, kW * cfg.scale, kH * cfg.scale * 6 / 5);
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
    void* pixels;
    int pitch;
    if (!SDL_LockTexture(tex_, nullptr, &pixels, &pitch))
        return;
    auto up = [](std::uint8_t v) { return static_cast<std::uint32_t>(((v & 63) << 2) | ((v & 63) >> 4)); };
    for (int y = 0; y < kH; ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(pixels) + y * pitch);
        for (int x = 0; x < kW; ++x) {
            const std::uint8_t* c = &f.dac[f.vga[static_cast<std::size_t>(y * kW + x)] * 3u];
            row[x] = up(c[0]) << 16 | up(c[1]) << 8 | up(c[2]);
        }
    }
    SDL_UnlockTexture(tex_);
    have_ = true;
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
    if (filter_ == 2) {
        // sharp-bilinear: nearest to an integer multiple ≥ the target, then bilinear down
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
    if (scanlines_ > 0) {
        // darken the lower half of each source row
        std::vector<SDL_FRect> rows(kH);
        const float rh = d.h / kH;
        for (int y = 0; y < kH; ++y)
            rows[static_cast<std::size_t>(y)] = {d.x, d.y + rh * (static_cast<float>(y) + 0.5f), d.w, rh * 0.5f};
        SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren_, 0, 0, 0, static_cast<Uint8>(scanlines_ * 255 / 100));
        SDL_RenderFillRects(ren_, rows.data(), kH);
        SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_NONE);
    }
}

} // namespace bifi::platform
