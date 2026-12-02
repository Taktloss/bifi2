// Bi-Fi 2 source port – frame-by-frame comparison with a recording of the original
// (development aid, not original). Docs: docs/TESTING.md (Bildweiser Vergleich).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/framereplay.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#include "engine/program.h"

namespace bifi::engine {

namespace {

constexpr std::uint16_t kCounterBlock = 0x1CE8, kCounterBytes = 0x18; // 12 words, timer.md

} // namespace

FrameReplay::FrameReplay(const std::string& path)
    : in_(path, std::ios::binary), slot_in_(path, std::ios::binary)
{
    if (!in_ || !slot_in_)
        throw std::runtime_error("Bildaufzeichnung fehlt: " + path);
}

FrameReplay::~FrameReplay()
{
    std::fprintf(stderr, "Bildvergleich: %ld Datensätze, %ld Bilder, davon %ld verglichen "
                         "(übrige mit Maus-Zeitscheibe), %ld mit Unterschieden (%ld Bytes); Mausaufrufe "
                         "nur im Original %ld, nur im Port %ld\n",
                 recs_, frames_, compared_, frames_diff_, bytes_diff_, skipped_, extra_);
}

bool FrameReplay::read(std::ifstream& in, std::uint32_t& tag, std::uint64_t& count, std::uint16_t* regs,
                       std::vector<std::uint8_t>* data)
{
    std::uint8_t h[40];
    if (!in.read(reinterpret_cast<char*>(h), sizeof h))
        return false;
    tag = static_cast<std::uint32_t>(h[0] | h[1] << 8 | h[2] << 16 | h[3] << 24);
    count = 0;
    for (int i = 7; i >= 0; --i)
        count = count << 8 | h[4 + i];
    for (int i = 0; i < 14; ++i)
        regs[i] = static_cast<std::uint16_t>(h[12 + 2 * i] | h[13 + 2 * i] << 8);
    if (tag < 1 || tag > 7)
        throw std::runtime_error("Bildaufzeichnung: unbekannte Kennung " + std::to_string(tag));
    if (tag == 1) {
        if (!data)
            return static_cast<bool>(in.seekg(kFrameData, std::ios::cur));
        data->resize(kFrameData);
        return static_cast<bool>(in.read(reinterpret_cast<char*>(data->data()), kFrameData));
    }
    if (tag == 7) {
        std::uint8_t d[4];
        if (!in.read(reinterpret_cast<char*>(d), sizeof d))
            return false;
        if (data == &data_)
            std::copy(d, d + 4, rng_);
    }
    if (tag == 6) {
        std::uint8_t d[8];
        if (!in.read(reinterpret_cast<char*>(d), sizeof d))
            return false;
        if (data == &data_ && std::getenv("BIFI_FRAMELOG_RNG"))
            std::fprintf(stderr, "RNG Bild %ld Original %04X:%04X (%u, %u)\n", frames_, d[2] | d[3] << 8,
                         d[0] | d[1] << 8, d[4] | d[5] << 8, d[6] | d[7] << 8);
    }
    return true;
}

bool FrameReplay::next(std::uint32_t tag)
{
    for (;;) {
        if (!have_) {
            if (!read(in_, tag_, count_, regs_, &data_))
                throw FatalExit(""); // end of the recording: XP01 ends normally
            ++recs_;
            have_ = true;
        }
        if (tag_ == 6) {
            have_ = false;
            continue;
        }
        if (tag_ == 2 || tag_ == 3) {
            slot_ran_ = true;
            have_ = false;
            continue;
        }
        if (tag_ == tag) {
            have_ = false;
            return true;
        }
        if (tag == 1 || tag == 7) { // the original made a synchronous call more
            if (skipped_++ < 20)
                std::fprintf(stderr, "Bildvergleich: Bild %ld: Original bei %04X:%04X (Kennung %u), Port nicht\n",
                             frames_, regs_[0], regs_[1], tag_);
            have_ = false;
            continue;
        }
        if (extra_++ < 20)
            std::fprintf(stderr, "Bildvergleich: Bild %ld: Port bei Kennung %u, Original nicht\n", frames_, tag);
        return false;
    }
}

void FrameReplay::on_frame(Program& x)
{
    next(1);
    snapshot(x);
    frame_count_ = count_;
    frame_since_slot_ = true;
    const bool compare = frames_ > 0 && !slot_ran_;
    slot_ran_ = false;
    if (compare) {
        ++compared_;
        int n = 0;
        std::string list;
        for (std::uint16_t o = 0; o < kDgroupSize; ++o) {
            if (o >= kCounterBlock && o < kCounterBlock + kCounterBytes)
                continue;
            const std::uint8_t p = x.ds.u8(o);
            if (p == data_[o])
                continue;
            if (n < 24) {
                char e[24];
                std::snprintf(e, sizeof e, " %04X:%02X/%02X", o, data_[o], p);
                list += e;
            }
            ++n;
        }
        const std::uint16_t rng = core::ghidra_seg(0x303D);
        for (std::uint16_t i = 0; i < 4; ++i) {
            const std::uint8_t p = x.mem.u8(rng, static_cast<std::uint16_t>(2 + i));
            if (p == data_[kDgroupSize + i])
                continue;
            if (n < 24) {
                char e[32];
                std::snprintf(e, sizeof e, " RNG+%u:%02X/%02X", i, data_[kDgroupSize + i], p);
                list += e;
            }
            ++n;
        }
        if (n) {
            ++frames_diff_;
            bytes_diff_ += n;
            std::fprintf(stderr, "Bild %ld: %d Bytes verschieden (DS:Adr Original/Port):%s%s\n", frames_, n,
                         list.c_str(), n > 24 ? " …" : "");
        }
    }
    ++frames_;
    for (std::uint16_t o = 0; o < kDgroupSize; ++o)
        x.ds.set8(o, data_[o]);
    for (std::uint16_t i = 0; i < 4; ++i)
        x.mem.set8(core::ghidra_seg(0x303D), static_cast<std::uint16_t>(2 + i), data_[kDgroupSize + i]);
}

// BIFI_FRAMELOG_SNAP=N:datei[,N:datei…] – 1 MB DOS memory at the entry of frame N (before the
// DGROUP is taken over), like LOGPOINT SNAP in the original.
void FrameReplay::snapshot(Program& x)
{
    const char* env = std::getenv("BIFI_FRAMELOG_SNAP");
    if (!env)
        return;
    std::string list = env;
    for (std::size_t p = 0; p < list.size();) {
        std::size_t e = list.find(',', p);
        if (e == std::string::npos)
            e = list.size();
        const std::string item = list.substr(p, e - p);
        p = e + 1;
        const auto c = item.find(':');
        if (c == std::string::npos || std::stol(item.substr(0, c)) != frames_)
            continue;
        if (std::FILE* f = std::fopen(item.substr(c + 1).c_str(), "wb")) {
            std::fwrite(x.mem.span_linear(0, 0x100000).data(), 1, 0x100000, f);
            std::fclose(f);
        }
    }
}

void FrameReplay::sync_rng(Program& x)
{
    if (!next(7))
        return;
    for (std::uint16_t i = 0; i < 4; ++i)
        x.mem.set8(core::ghidra_seg(0x303D), static_cast<std::uint16_t>(2 + i), rng_[i]);
}

void FrameReplay::on_rnd(std::uint16_t lo, std::uint16_t hi)
{
    if (std::getenv("BIFI_FRAMELOG_RNG"))
        std::fprintf(stderr, "RNG Bild %ld Port (%u, %u)\n", frames_, lo, hi);
}

bool FrameReplay::slot_begin()
{
    if (frame_since_slot_) {
        frame_since_slot_ = false;
        return false;
    }
    in_slot_ = true;
    slot_loaded_ = false;
    return true;
}

// Next slot pair (tag 2, then 3) after the last frame record taken by the main position.
void FrameReplay::slot_load()
{
    slot_loaded_ = true;
    slot_mx_ = slot_my_ = 0;
    std::uint32_t tag;
    std::uint64_t count;
    std::uint16_t regs[14];
    while (!slot_eof_) {
        if (!read(slot_in_, tag, count, regs, nullptr)) {
            slot_eof_ = true;
            break;
        }
        if (count <= frame_count_ && frame_count_ != 0)
            continue;
        if (tag == 2) {
            slot_mx_ = static_cast<std::int16_t>(regs[4]);
            slot_my_ = static_cast<std::int16_t>(regs[5]);
        } else if (tag == 3) {
            slot_btn_ = regs[2];
            return;
        }
    }
}

std::pair<std::int16_t, std::int16_t> FrameReplay::mickeys()
{
    if (in_slot_) {
        slot_load();
        return {slot_mx_, slot_my_};
    }
    if (!next(4))
        return {0, 0};
    return {static_cast<std::int16_t>(regs_[4]), static_cast<std::int16_t>(regs_[5])};
}

std::uint16_t FrameReplay::buttons()
{
    if (in_slot_) {
        if (!slot_loaded_)
            slot_load();
        return slot_btn_;
    }
    return next(5) ? regs_[2] : 0;
}

std::pair<std::int16_t, std::int16_t> Program::replay_mickeys() const { return replay->mickeys(); }
std::uint16_t Program::replay_buttons() const { return replay->buttons(); }

} // namespace bifi::engine
