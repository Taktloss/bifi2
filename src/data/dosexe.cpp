// Bi-Fi 2 source port – load image of the original DOS executables.
// PARSEC layers as analysed in docs/BINARY.md (tools/re/unparsec.py); LZEXE 0.91 data
// format as documented publicly (verified against reference images, 2026-10-24).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "data/dosexe.h"

#include <cstring>

namespace bifi::data {

namespace {

constexpr std::uint16_t kNS = 0x534E; // check word "NS" of both PARSEC layers

std::uint16_t word(const std::vector<std::uint8_t>& b, std::size_t off)
{
    return rd16(Bytes(b), off);
}

void put_word(std::vector<std::uint8_t>& b, std::size_t off, std::uint16_t v)
{
    b[off] = static_cast<std::uint8_t>(v);
    b[off + 1] = static_cast<std::uint8_t>(v >> 8);
}

// Layer 1 (stub offset 01D0): plain = cipher ^ bp ^ word(stub[bx]); bp += plain,
// bx = 01D0 + n (byte steps), restarting every 73 words.
void parsec_layer1(std::vector<std::uint8_t>& stub)
{
    std::size_t si = 0x000C;
    unsigned cx = 0x1C2 / 2;
    std::uint16_t bp = 0, ax = 0;
    while (cx) {
        unsigned dx = 0x49;
        std::size_t bx = 0x01D0;
        while (true) {
            ax = static_cast<std::uint16_t>(word(stub, si) ^ bp ^ word(stub, bx));
            bp = static_cast<std::uint16_t>(bp + ax);
            put_word(stub, si, ax);
            si += 2;
            ++bx;
            --dx;
            --cx;
            if (cx == 0 || dx == 0)
                break;
        }
    }
    if (ax != kNS)
        throw DataError("PARSEC layer 1 check failed");
}

// Layer 2 (stub offset 0187): five words, plain = cipher ^ bx; bx = rcr(bx + plain).
// Returns the entry CS:IP / SS:SP of the wrapped (LZEXE) program.
void parsec_layer2(const std::vector<std::uint8_t>& stub, std::uint16_t out[4])
{
    std::uint16_t bx = 0x1234;
    std::uint16_t w[5];
    for (int i = 0; i < 5; ++i) {
        w[i] = static_cast<std::uint16_t>(word(stub, 2 * i) ^ bx);
        std::uint32_t s = static_cast<std::uint32_t>(bx) + w[i];
        bx = static_cast<std::uint16_t>(((s & 0xFFFF) >> 1) | ((s >> 16) << 15));
    }
    if (w[4] != kNS)
        throw DataError("PARSEC layer 2 check failed");
    std::memcpy(out, w, 4 * sizeof(std::uint16_t));
}

class LzBits {
public:
    LzBits(Bytes src) : src_(src) { refill(); }

    unsigned bit()
    {
        unsigned b = word_ & 1;
        word_ >>= 1;
        if (--count_ == 0)
            refill();
        return b;
    }
    std::uint8_t byte()
    {
        if (pos_ >= src_.size())
            throw DataError("LZEXE: compressed data ends early");
        return src_[pos_++];
    }

private:
    void refill()
    {
        word_ = rd16(src_, pos_);
        pos_ += 2;
        count_ = 16;
    }
    Bytes src_;
    std::size_t pos_ = 0;
    std::uint16_t word_ = 0;
    unsigned count_ = 0;
};

// LZEXE 0.91: compressed program at the start of the image, decompressor (header
// block IP CS SP SS cpara …) at segment `lz_cs`, relocation table at decompressor +0x158.
DosImage unlzexe91(Bytes program, std::uint16_t lz_cs)
{
    const std::size_t dec = static_cast<std::size_t>(lz_cs) * 16;
    if (dec + 0x158 > program.size() || std::memcmp(&program[dec + 0xF7], "*FAB*", 5) != 0)
        throw DataError("LZEXE 0.91 decompressor not found");
    DosImage img;
    img.ip = rd16(program, dec);
    img.cs = rd16(program, dec + 2);
    img.sp = rd16(program, dec + 4);
    img.ss = rd16(program, dec + 6);
    const std::size_t cpara = rd16(program, dec + 8);
    LzBits in(program.first(std::min(program.size(), cpara * 16)));
    auto& out = img.image;
    while (true) {
        std::size_t len;
        std::ptrdiff_t span;
        if (in.bit()) {
            out.push_back(in.byte());
            continue;
        }
        if (!in.bit()) {
            len = (in.bit() << 1 | in.bit()) + 2u;
            span = static_cast<std::ptrdiff_t>(in.byte()) - 0x100;
        } else {
            unsigned lo = in.byte(), hi = in.byte();
            span = static_cast<std::ptrdiff_t>(lo | (hi & 0xF8) << 5) - 0x2000;
            len = (hi & 7) + 2u;
            if (len == 2) {
                len = in.byte();
                if (len == 0)
                    break; // end of data
                if (len == 1)
                    continue; // segment change marker
                ++len;
            }
        }
        if (static_cast<std::size_t>(-span) > out.size())
            throw DataError("LZEXE: invalid back reference");
        for (std::size_t i = 0; i < len; ++i) {
            std::uint8_t b = out[out.size() - static_cast<std::size_t>(-span)];
            out.push_back(b);
        }
    }
    std::size_t r = dec + 0x158;
    std::uint32_t seg = 0, off = 0;
    while (true) {
        unsigned s = program[r++];
        if (s == 0) {
            s = rd16(program, r);
            r += 2;
            if (s == 0) {
                seg += 0x0FFF;
                continue;
            }
            if (s == 1)
                break;
        }
        off += s;
        while (off > 0xFFFF) {
            off -= 0x10;
            ++seg;
        }
        img.relocations.push_back(seg * 16 + off);
    }
    return img;
}

} // namespace

Bytes DosImage::at(std::uint16_t ghidra_seg, std::uint16_t off, std::size_t len) const
{
    if (ghidra_seg < 0x1000)
        throw DataError("address below load base");
    std::size_t lin = static_cast<std::size_t>(ghidra_seg - 0x1000) * 16 + off;
    if (lin + len > image.size())
        throw DataError("address beyond program image");
    return Bytes(image).subspan(lin, len);
}

DosImage unpack_game_exe(Bytes f)
{
    if (f.size() < 0x20 || rd16(f, 0) != 0x5A4D || std::memcmp(&f[0x1C], "PRSC", 4) != 0 ||
        rd16(f, 0x14) != 0x01D0 || rd16(f, 6) != 0)
        throw DataError("not a PARSEC-wrapped game executable");
    std::size_t total = static_cast<std::size_t>(rd16(f, 4)) * 512;
    if (std::uint16_t last = rd16(f, 2))
        total -= 512 - last;
    std::size_t hdr = static_cast<std::size_t>(rd16(f, 8)) * 16;
    if (total > f.size() || hdr > total)
        throw DataError("executable is truncated");
    Bytes image = f.subspan(hdr, total - hdr);
    std::size_t stub_off = static_cast<std::size_t>(rd16(f, 0x16)) * 16;
    if (stub_off >= image.size())
        throw DataError("PARSEC stub missing");
    std::vector<std::uint8_t> stub(image.begin() + stub_off, image.end());
    parsec_layer1(stub);
    std::uint16_t regs[4];
    parsec_layer2(stub, regs); // IP CS SP SS of the LZEXE program
    if (regs[0] != 0x000E)
        throw DataError("wrapped program is not LZEXE 0.91");
    return unlzexe91(image.first(stub_off), regs[1]);
}

} // namespace bifi::data
