// Bi-Fi 2 source port – emulated PC hardware for the sound drivers (see pchw.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/pchw.h"

#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

#include "core/vtime.h"

namespace bifi::core {

// ---------------------------------------------------------------- 8259 pair (fully nested)

void Pic::raise(unsigned irq)
{
    if (irq >= 16)
        return;
    if (irq >= 8)
        irr[1] = static_cast<std::uint8_t>(irr[1] | 1u << (irq - 8));
    else
        irr[0] = static_cast<std::uint8_t>(irr[0] | 1u << irq);
    deliver();
}

std::uint8_t Pic::in(std::uint16_t port)
{
    const unsigned p = port == 0x20 || port == 0x21 ? 0 : 1;
    return (port & 1) ? imr[p] : irr[p]; // OCW3 default: IRR
}

void Pic::out(std::uint16_t port, std::uint8_t v)
{
    const unsigned p = port == 0x20 || port == 0x21 ? 0 : 1;
    if (port & 1) {
        imr[p] = v;
    } else if (v == 0x20) { // non-specific EOI: highest-priority (lowest-numbered) in service
        for (unsigned i = 0; i < 8; ++i)
            if (isr[p] & 1u << i) {
                isr[p] = static_cast<std::uint8_t>(isr[p] & ~(1u << i));
                break;
            }
    } // other ICW/OCW: not used by the drivers
    deliver();
}

void Pic::set_if(bool on)
{
    if_ = on;
    deliver();
}

void Pic::deliver()
{
    while (if_ && !delivering_) {
        int vec = -1;
        for (unsigned i = 0; i < 8 && vec < 0; ++i) {
            if (isr[0] & 1u << i)
                break; // equal or higher priority in service
            if (imr[0] & 1u << i)
                continue;
            if (i == 2) { // cascade: slave requests
                for (unsigned k = 0; k < 8; ++k) {
                    if (isr[1] & 1u << k)
                        break;
                    if ((irr[1] & ~imr[1]) & 1u << k) {
                        irr[1] = static_cast<std::uint8_t>(irr[1] & ~(1u << k));
                        isr[1] = static_cast<std::uint8_t>(isr[1] | 1u << k);
                        isr[0] = static_cast<std::uint8_t>(isr[0] | 4u);
                        vec = static_cast<int>(0x70 + k);
                        break;
                    }
                }
            } else if (irr[0] & 1u << i) {
                irr[0] = static_cast<std::uint8_t>(irr[0] & ~(1u << i));
                isr[0] = static_cast<std::uint8_t>(isr[0] | 1u << i);
                vec = static_cast<int>(8 + i);
            }
        }
        if (vec < 0)
            return;
        // INT: IF cleared until IRET; the handler runs to its end before anything else.
        delivering_ = true;
        if_ = false;
        if (on_irq)
            on_irq(static_cast<std::uint8_t>(vec));
        if_ = true;
        delivering_ = false;
    }
}

// ---------------------------------------------------------------- 8237 (channels 0–3)

namespace {
int page_channel(std::uint16_t port)
{
    switch (port) {
    case 0x87: return 0;
    case 0x83: return 1;
    case 0x81: return 2;
    case 0x82: return 3;
    default: return -1;
    }
}
} // namespace

std::uint8_t Dma8237::in(std::uint16_t port)
{
    if (port < 8) {
        Channel& c = ch[port >> 1];
        const std::uint16_t v = (port & 1) ? c.count : c.addr;
        const auto b = static_cast<std::uint8_t>(flipflop ? v >> 8 : v);
        flipflop = !flipflop;
        return b;
    }
    if (port == 0x08) {
        const std::uint8_t s = status;
        status = static_cast<std::uint8_t>(status & 0xF0);
        return s;
    }
    if (const int c = page_channel(port); c >= 0)
        return ch[static_cast<unsigned>(c)].page;
    return 0xFF;
}

void Dma8237::out(std::uint16_t port, std::uint8_t v)
{
    if (port < 8) {
        Channel& c = ch[port >> 1];
        std::uint16_t& base = (port & 1) ? c.base_count : c.base_addr;
        std::uint16_t& cur = (port & 1) ? c.count : c.addr;
        base = flipflop ? static_cast<std::uint16_t>((base & 0x00FF) | v << 8) : static_cast<std::uint16_t>((base & 0xFF00) | v);
        cur = base;
        flipflop = !flipflop;
        return;
    }
    switch (port) {
    case 0x08: // command
    case 0x09: // request
        return;
    case 0x0A: ch[v & 3].masked = (v & 4) != 0; return;
    case 0x0B: ch[v & 3].mode = v; return;
    case 0x0C: flipflop = false; return;
    case 0x0D: // master clear
        flipflop = false;
        status = 0;
        for (auto& c : ch)
            c.masked = true;
        return;
    case 0x0E:
        for (auto& c : ch)
            c.masked = false;
        return;
    case 0x0F:
        for (unsigned i = 0; i < 4; ++i)
            ch[i].masked = (v >> i & 1) != 0;
        return;
    default:
        if (const int c = page_channel(port); c >= 0)
            ch[static_cast<unsigned>(c)].page = v;
        return;
    }
}

unsigned Dma8237::read(const DosMemory& mem, unsigned c, std::uint8_t* dst, unsigned n)
{
    Channel& k = ch[c & 3];
    unsigned i = 0;
    while (i < n && !k.masked) {
        dst[i++] = mem.b((static_cast<std::uint32_t>(k.page) << 16 | k.addr) & 0xFFFFF);
        k.addr = static_cast<std::uint16_t>((k.mode & 0x20) ? k.addr - 1 : k.addr + 1);
        if (k.count != 0) {
            --k.count;
            continue;
        }
        status = static_cast<std::uint8_t>(status | 1u << (c & 3)); // terminal count
        if (k.mode & 0x10) {                                         // auto-init
            k.addr = k.base_addr;
            k.count = k.base_count;
        } else {
            k.count = 0xFFFF;
            k.masked = true;
        }
    }
    return i;
}

// ---------------------------------------------------------------- PIT channel 2, port 61h

std::uint8_t Pit2::in(std::uint16_t port)
{
    if (port == 0x61)
        return port61_;
    if (port != 0x42)
        return 0xFF;
    if (port61_ & 1)
        --count_; // one tick per read (model, see pchw.h)
    const std::uint16_t v = latched_ ? latch_ : count_;
    std::uint8_t b;
    switch (ctrl_ >> 4 & 3) {
    case 1: b = static_cast<std::uint8_t>(v); latched_ = false; break;
    case 2: b = static_cast<std::uint8_t>(v >> 8); latched_ = false; break;
    default:
        b = static_cast<std::uint8_t>(hi_next_ ? v >> 8 : v);
        if (hi_next_)
            latched_ = false;
        hi_next_ = !hi_next_;
        break;
    }
    return b;
}

void Pit2::out(std::uint16_t port, std::uint8_t v)
{
    if (port == 0x61) {
        const bool rise = !(port61_ & 1) && (v & 1);
        port61_ = v;
        const unsigned mode = ctrl_ >> 1 & 7;
        if (rise && (mode == 1 || mode == 5))
            count_ = reload_;
        return;
    }
    if (port == 0x43) {
        if ((v >> 6) != 2)
            return; // other channels: the virtual PIT (vtime.h)
        if ((v >> 4 & 3) == 0) {
            latch_ = count_;
            latched_ = true;
            hi_next_ = false;
            return;
        }
        ctrl_ = v;
        hi_next_ = whi_next_ = false;
        return;
    }
    if (port != 0x42)
        return;
    switch (ctrl_ >> 4 & 3) {
    case 1: reload_ = v; break;
    case 2: reload_ = static_cast<std::uint16_t>(v << 8); break;
    default:
        reload_ = whi_next_ ? static_cast<std::uint16_t>((reload_ & 0xFF) | v << 8) : v;
        whi_next_ = !whi_next_;
        if (whi_next_)
            return; // low byte only so far
        break;
    }
    count_ = reload_;
}

// ---------------------------------------------------------------- Sound Blaster 16

Sb16::Sb16(Pic& pic, Dma8237& dma8237, const DosMemory& mem) : pic_(pic), dma_(dma8237), mem_(mem)
{
    // Mixer values read by the original in DOSBox-X (docs/modules/pchw.md).
    for (unsigned r = 0x32; r <= 0x35; ++r)
        mixer[r] = 0xF8;
    // Not read by the original; DOSBox-X CTMIXER_Reset sets master and CD to 31 as well.
    for (unsigned r : {0x30u, 0x31u, 0x36u, 0x37u})
        mixer[r] = 0xF8;
}

namespace {
// SB Pro volume registers (4 bit left/right) and the SB16 register pair they act on.
// Behaviour as DOSBox-X sblaster.cpp (SETPROVOL/MAKEPROVOL, type SB16): write sets the
// 5-bit values (nibble << 1) | 1, read packs bits 4..1 of both values.
// UNVERIFIED: identical on a real CT1745 mixer (DOSBox-X is the reference of the observations).
int sbpro_pair(std::uint8_t index)
{
    switch (index) {
    case 0x04: return 0x32; // voice
    case 0x22: return 0x30; // master
    case 0x26: return 0x34; // FM
    case 0x28: return 0x36; // CD
    default: return -1;
    }
}
} // namespace

void Sb16::reset()
{
    out_.clear();
    need_ = got_ = 0;
    irq8_pending_ = false;
    speaker_ = false;
    mode_ = Mode::Off;
    paused_ = exit_auto_ = false;
}

namespace {
unsigned dsp_params(std::uint8_t c)
{
    if ((c & 0xF0) == 0xB0 || (c & 0xF0) == 0xC0)
        return 3;
    switch (c) {
    case 0x10: case 0x40: case 0xE0: case 0xE2: case 0xE4: return 1;
    case 0x14: case 0x16: case 0x17: case 0x41: case 0x42: case 0x48: case 0x80: return 2;
    default: return 0;
    }
}
} // namespace

std::uint8_t Sb16::in(std::uint16_t port)
{
    switch (port - base) {
    case 0x5:
        switch (mixer_index_) {
        case 0x80: return irq == 2 ? 1 : irq == 5 ? 2 : irq == 7 ? 4 : irq == 10 ? 8 : 0;
        case 0x81: return static_cast<std::uint8_t>(1u << dma);
        case 0x82: return irq8_pending_ ? 1 : 0;
        default:
            if (const int r = sbpro_pair(mixer_index_); r >= 0) {
                const unsigned l = mixer[r] >> 3, rr = mixer[r + 1] >> 3;
                return static_cast<std::uint8_t>(((l & 0x1E) << 3) | ((rr & 0x1E) >> 1));
            }
            return mixer[mixer_index_];
        }
    case 0xA:
        if (!out_.empty()) {
            last_ = out_.front();
            out_.pop_front();
        }
        return last_;
    case 0xC: // write status, DOSBox: busy for 8 of every 16 reads
        if (in_reset_)
            return 0xFF;
        ++write_busy_;
        return (write_busy_ & 8) ? 0xFF : 0x7F;
    case 0xE: // read status; acknowledges the 8-bit IRQ
        irq8_pending_ = false;
        return out_.empty() ? 0x7F : 0xFF;
    default:
        return 0xFF;
    }
}

void Sb16::out(std::uint16_t port, std::uint8_t v)
{
    switch (port - base) {
    case 0x4: mixer_index_ = v; return;
    case 0x5:
        if (const int r = sbpro_pair(mixer_index_); r >= 0) {
            mixer[r] = static_cast<std::uint8_t>((((v & 0xF0) >> 3) | 1) << 3);
            mixer[r + 1] = static_cast<std::uint8_t>((((v & 0x0F) << 1) | 1) << 3);
            return;
        }
        mixer[mixer_index_] = v;
        return;
    case 0x6:
        if (v & 1) {
            in_reset_ = true;
            reset();
        } else if (in_reset_) {
            in_reset_ = false;
            put(0xAA);
        }
        return;
    case 0xC:
        if (in_reset_)
            return;
        if (need_) {
            par_[got_++] = v;
            if (got_ == need_) {
                need_ = 0;
                command(cmd_);
            }
            return;
        }
        cmd_ = v;
        got_ = 0;
        need_ = dsp_params(v);
        if (!need_)
            command(v);
        return;
    default:
        return;
    }
}

void Sb16::command(std::uint8_t c)
{
    const unsigned len = (par_[0] | par_[1] << 8) + 1u;
    if ((c & 0xF0) == 0xC0) { // 8-bit DMA: Cx mode, length
        block_ = (par_[1] | par_[2] << 8) + 1u;
        channels_ = (par_[0] & 0x20) ? 2 : 1;
        mode_ = (c & 0x04) ? Mode::Auto : Mode::Single;
        exit_auto_ = paused_ = false;
        start_block();
        return;
    }
    switch (c) {
    case 0x14: // 8-bit single cycle
        block_ = len;
        channels_ = 1;
        mode_ = Mode::Single;
        exit_auto_ = paused_ = false;
        start_block();
        return;
    case 0x1C: // 8-bit auto-init with the 48h block size
        channels_ = 1;
        mode_ = Mode::Auto;
        exit_auto_ = paused_ = false;
        start_block();
        return;
    case 0x40: rate_ = 1000000u / (256u - par_[0]); return;
    case 0x41:
    case 0x42: rate_ = static_cast<unsigned>(par_[0] << 8 | par_[1]); return;
    case 0x48: block_ = len; return;
    case 0xD0: // pause: the remaining time of the block is kept
        if (mode_ != Mode::Off && !paused_) {
            paused_ = true;
            block_end_ = block_end_ > now_ ? block_end_ - now_ : 0;
        }
        return;
    case 0xD4:
        if (paused_) {
            paused_ = false;
            block_end_ += now_;
        }
        return;
    case 0xD1: speaker_ = true; return;
    case 0xD3: speaker_ = false; return;
    case 0xDA: exit_auto_ = true; return;
    case 0xE0: put(static_cast<std::uint8_t>(~par_[0])); return;
    case 0xE1: put(4); put(5); return; // DSP 4.05
    case 0xF2:
        irq8_pending_ = true;
        pic_.raise(irq);
        return;
    default:
        return; // 10h (direct output), mixer-less commands: no effect in this model
    }
}

void Sb16::start_block()
{
    cur_block_ = block_;
    cur_rate_ = rate_ ? rate_ : 1;
    std::vector<std::uint8_t> buf(cur_block_);
    const unsigned got = dma_.read(mem_, dma, buf.data(), cur_block_);
    block_start_ = now_;
    const std::uint64_t frames = got / channels_;
    if (on_output && got)
        on_output(block_start_, buf.data(), got, channels_, cur_rate_);
    if (got < cur_block_) { // DMA masked: the card waits for data (no further IRQ)
        mode_ = Mode::Off;
        return;
    }
    block_end_ = block_start_ + (frames * kPitHz + cur_rate_ - 1) / cur_rate_;
}

std::uint64_t Sb16::next_event() const
{
    return (mode_ == Mode::Off || paused_) ? std::numeric_limits<std::uint64_t>::max() : block_end_;
}

void Sb16::run_until(std::uint64_t tick)
{
    while (mode_ != Mode::Off && !paused_ && block_end_ <= tick) {
        now_ = block_end_;
        if (mode_ == Mode::Single || exit_auto_) {
            mode_ = Mode::Off;
            exit_auto_ = false;
        } else {
            start_block(); // the next block is fetched as this one ends, then the IRQ
        }
        irq8_pending_ = true;
        pic_.raise(irq);
    }
    if (tick > now_)
        now_ = tick;
}

// ---------------------------------------------------------------- bus

std::uint8_t PcHw::in(std::uint16_t port)
{
    if (port < 0x10 || (port >= 0x81 && port <= 0x87))
        return dma.in(port);
    if (port == 0x20 || port == 0x21 || port == 0xA0 || port == 0xA1)
        return pic.in(port);
    if (port == 0x42 || port == 0x43 || port == 0x61)
        return pit2.in(port);
    if (sb.owns(port))
        return sb.in(port);
    if (port >= 0x200 && port < 0x400)
        return 0xFF; // open bus (no card there)
    char msg[48];
    std::snprintf(msg, sizeof msg, "PcHw: IN %04Xh not emulated", port);
    throw std::logic_error(msg);
}

void PcHw::out(std::uint16_t port, std::uint8_t v)
{
    if (port < 0x10 || (port >= 0x81 && port <= 0x87))
        return dma.out(port, v);
    if (port == 0x20 || port == 0x21 || port == 0xA0 || port == 0xA1)
        return pic.out(port, v);
    if (port == 0x42 || port == 0x43 || port == 0x61)
        return pit2.out(port, v);
    if (sb.owns(port))
        return sb.out(port, v);
    if (port >= 0x200 && port < 0x400)
        return; // open bus
    char msg[48];
    std::snprintf(msg, sizeof msg, "PcHw: OUT %04Xh, %02Xh not emulated", port, v);
    throw std::logic_error(msg);
}

} // namespace bifi::core
