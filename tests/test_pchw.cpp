// Bi-Fi 2 source port – tests for the emulated sound hardware (core/pchw.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include <vector>

#include "core/pchw.h"
#include "core/pcm.h"
#include "core/vtime.h"
#include "test.h"

using namespace bifi::core;

TEST("sb16 dsp reset, version and write status")
{
    DosMemory mem;
    PcHw hw(mem);
    hw.out(0x226, 1);
    CHECK_EQ(hw.in(0x22C), 0xFF); // in reset
    hw.out(0x226, 0);
    CHECK_EQ(hw.in(0x22E) & 0x80, 0x80);
    CHECK_EQ(hw.in(0x22A), 0xAA);
    CHECK_EQ(hw.in(0x22E) & 0x80, 0);
    hw.out(0x22C, 0xE1);
    CHECK_EQ(hw.in(0x22A), 4);
    CHECK_EQ(hw.in(0x22A), 5);
    int busy = 0;
    for (int i = 0; i < 16; ++i)
        busy += hw.in(0x22C) >> 7;
    CHECK_EQ(busy, 8);
}

TEST("sb16 mixer: SB Pro volume registers act on the SB16 pairs (as DOSBox-X)")
{
    DosMemory mem;
    PcHw hw(mem);
    hw.out(0x224, 0x04);
    CHECK_EQ(hw.in(0x225), 0xFF); // 32h/33h = F8h after reset
    hw.out(0x225, 0xAA);
    CHECK_EQ(hw.sb.mixer[0x32], 0xA8); // (Ah << 1 | 1) << 3
    CHECK_EQ(hw.sb.mixer[0x33], 0xA8);
    CHECK_EQ(hw.in(0x225), 0xAA);
    hw.out(0x224, 0x26);
    hw.out(0x225, 0xCE);
    CHECK_EQ(hw.sb.mixer[0x34], 0xC8);
    CHECK_EQ(hw.sb.mixer[0x35], 0xE8);
    hw.out(0x224, 0x35);
    hw.out(0x225, 0x10); // SB16 register: low bit of the 5-bit value is lost in the SB Pro view
    hw.out(0x224, 0x26);
    CHECK_EQ(hw.in(0x225), 0xC1);
    hw.out(0x224, 0x22);
    CHECK_EQ(hw.in(0x225), 0xFF); // 30h/31h
}

TEST("sb16 F2 raises IRQ 7 through the PIC; masked requests wait")
{
    DosMemory mem;
    PcHw hw(mem);
    std::vector<int> vecs;
    hw.pic.on_irq = [&](std::uint8_t v) {
        vecs.push_back(v);
        hw.in(0x22E);      // acknowledge at the card
        hw.out(0x20, 0x20); // EOI
    };
    hw.out(0x22C, 0xF2); // IMR F8h: IRQ 7 masked
    CHECK(vecs.empty());
    hw.out(0x21, 0x78);
    CHECK_EQ(vecs.size(), 1u);
    CHECK_EQ(vecs[0], 0x0F);
    hw.pic.set_if(false);
    hw.out(0x22C, 0xF2);
    CHECK_EQ(vecs.size(), 1u);
    hw.pic.set_if(true);
    CHECK_EQ(vecs.size(), 2u);
    CHECK_EQ(hw.pic.isr[0], 0);
}

TEST("sb16 8-bit stereo auto-init: blocks from the DMA double buffer, IRQ per block, DAh ends")
{
    DosMemory mem;
    PcHw hw(mem);
    const std::uint32_t buf = 0x44B6A;
    for (unsigned i = 0; i < 0x200; ++i)
        mem.b(buf + i) = static_cast<std::uint8_t>(i < 0x100 ? 1 : 2);
    std::vector<std::pair<std::uint64_t, unsigned>> blocks; // start, first byte
    hw.sb.on_output = [&](std::uint64_t t, const std::uint8_t* d, unsigned n, unsigned ch, unsigned rate) {
        CHECK_EQ(n, 0x100u);
        CHECK_EQ(ch, 2u);
        CHECK_EQ(rate, 22050u);
        blocks.emplace_back(t, d[0]);
    };
    int irqs = 0;
    hw.pic.on_irq = [&](std::uint8_t) { ++irqs, hw.in(0x22E), hw.out(0x20, 0x20); };
    hw.out(0x21, 0x78);
    // DMA channel 1: mode 59h (auto-init, read, channel 1), address, 1FFh, page 4
    hw.out(0x0A, 5);
    hw.out(0x0C, 0);
    hw.out(0x0B, 0x59);
    hw.out(0x02, 0x6A);
    hw.out(0x02, 0x4B);
    hw.out(0x0C, 0);
    hw.out(0x03, 0xFF);
    hw.out(0x03, 0x01);
    hw.out(0x83, 0x04);
    hw.out(0x0A, 1);
    for (std::uint8_t b : {0x41, 0x56, 0x22, 0xC6, 0x20, 0xFF, 0x00})
        hw.out(0x22C, b);
    CHECK_EQ(blocks.size(), 1u);
    const std::uint64_t block = (128ull * kPitHz + 22049) / 22050;
    hw.sb.run_until(block * 3);
    CHECK_EQ(irqs, 3);
    CHECK_EQ(blocks.size(), 4u);
    CHECK_EQ(blocks[1].first, block);
    CHECK_EQ(blocks[0].second, 1u);
    CHECK_EQ(blocks[1].second, 2u);
    CHECK_EQ(blocks[2].second, 1u);
    CHECK_EQ(hw.in(0x08) & 2, 2); // terminal count of channel 1 seen
    hw.out(0x22C, 0xDA);
    hw.sb.run_until(block * 10);
    CHECK_EQ(irqs, 4);
    CHECK_EQ(blocks.size(), 4u);
}

TEST("pit channel 2 one-shot delay counts one tick per read")
{
    DosMemory mem;
    PcHw hw(mem);
    hw.out(0x61, hw.in(0x61) & 0xFC);
    hw.out(0x43, 0xA2); // channel 2, MSB only, mode 1 (as DMA3 1076): count C800h
    hw.out(0x42, 0xC8);
    hw.out(0x61, 1);    // gate rises: counting starts
    unsigned reads = 0;
    while (hw.in(0x42) != 0)
        ++reads;
    CHECK_EQ(reads, 0xC700u); // the high byte reaches 0 after C701h ticks
}

TEST("pcm output: blocks at their PIT time, stereo, gain, linear between frames, silence after")
{
    PcmOut pcm;
    // 4 stereo frames at 1000 Hz from tick 1193182 (1 s): left 80h+40h, right 80h−40h
    const std::uint8_t a[8] = {0xC0, 0x40, 0xC0, 0x40, 0xC0, 0x40, 0xC0, 0x40};
    pcm.block(kPitHz, a, 8, 2, 1000, 1.0f, 0.5f);
    // output at 2000 Hz: sample 2000 = 1 s; block covers samples 2000…2007
    std::vector<std::int16_t> buf(2 * 12, 0);
    pcm.mix(1996, 2000, buf);
    CHECK_EQ(buf[0], 0);                      // before the block
    CHECK_EQ(buf[2 * 4], 0x40 * 256);         // first frame, left
    CHECK_EQ(buf[2 * 4 + 1], -0x40 * 128);    // right with gain 0.5
    CHECK_EQ(buf[2 * 11], 0x40 * 256);        // last frame, held (the next block is not known yet)
    std::vector<std::int16_t> after(2 * 4, 0);
    pcm.mix(2009, 2000, after);
    CHECK_EQ(after[0], 0);                    // the card stopped
    // a following block continues it: linear between the last frame and the next one
    const std::uint8_t m[2] = {0x80, 0x80};
    PcmOut p2;
    p2.block(0, a, 2, 1, 1000, 1.0f, 1.0f);   // mono C0h, 40h
    p2.block(kPitHz * 2 / 1000 + 1, m, 2, 1, 1000, 1.0f, 1.0f);
    std::vector<std::int16_t> lin(2 * 2, 0);
    p2.mix(1, 2000, lin);                     // t = 0.5 ms: halfway between C0h and 40h
    CHECK_EQ(lin[0], 0);
    CHECK_EQ(lin[1], 0);
}
