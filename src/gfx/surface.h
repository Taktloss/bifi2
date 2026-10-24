// Bi-Fi 2 source port – drawing surface primitives of the original (XP01 2B72, assembler).
// All routines draw without clipping; addresses are 16-bit offsets inside the surface's
// segment (they wrap at 64 KiB). Writes beyond the port's buffer are dropped; for the VGA
// screen the buffer is the whole 64-KiB segment.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>

namespace bifi::gfx {

// Current drawing surface (orig: 2B72 CS:02EE far pixels, CS:02F2 width = pitch, CS:02F4 height).
struct Surface {
    std::uint8_t* pixels = nullptr;
    std::size_t size = 0;   // bytes available at `pixels`
    std::uint16_t w = 320;  // also the line pitch
    std::uint16_t h = 200;
};

class Surfaces {
public:
    // `vga` = the whole A000 segment (64 KiB).
    explicit Surfaces(std::span<std::uint8_t, 0x10000> vga) : vga_(vga) { set(nullptr); }

    // orig: XP01 2B72:0224 surf_set – nullptr selects the VGA screen (A000:0000, 320×200).
    void set(const Surface* s);
    // orig: XP01 2B72:019A surf_get
    Surface get() const { return cur_; }

    void get_image(int x, int y, int w, int h, std::span<std::uint8_t> dst) const; // 2B72:0008
    void put_image(int x, int y, std::span<const std::uint8_t> img);              // 2B72:0048
    void put_image_part(int x, int y, std::span<const std::uint8_t> img, int sx, int sy, int w,
                        int h);                                                   // 2B72:0082
    void fill_rect(int x, int y, int w, int h, int color);                        // 2B72:00D2
    void clear(int color);                                                        // 2B72:010A
    void hline(int x, int y, int len, int color);                                 // 2B72:0140
    void vline(int x, int y, int len, int color);                                 // 2B72:0170
    void blit_to_screen(int sx, int sy, int w, int h, int dx, int dy);             // 2B72:01BA
    void frame_rect(int x, int y, int w, int h, int color);                        // 2B72:026A

private:
    void put(std::uint16_t off, std::uint8_t v);
    std::uint8_t at(std::uint16_t off) const;
    // "rep stosw/movsw" + odd byte like the original: a word at offset 0xFFFF puts its second
    // byte beyond the segment (DOSBox/386 behaviour, no wrap) and the next word starts at 1.
    template <typename Src>
    void store_run(std::uint16_t& di, std::uint16_t n, Src&& src);
    std::uint16_t offset(int x, int y) const
    {
        return static_cast<std::uint16_t>(static_cast<std::uint16_t>(y) * cur_.w + static_cast<std::uint16_t>(x));
    }

    std::span<std::uint8_t, 0x10000> vga_;
    Surface cur_{};
};

} // namespace bifi::gfx
