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

bool rng_listing() { return std::getenv("BIFI_FRAMELOG_RNG") != nullptr; }

} // namespace

FrameReplay::FrameReplay(const std::string& path)
    : in_(path, std::ios::binary), slot_in_(path, std::ios::binary), look_in_(path, std::ios::binary)
{
    if (!in_ || !slot_in_ || !look_in_)
        throw std::runtime_error("Bildaufzeichnung fehlt: " + path);
    // BIFI_FRAMELOG_FORCE=N[:k][,N[:k]…]: frames whose slot ran before the frame logic used the
    // mouse (found by an earlier run: "Bild N (Zeitscheibe)" with differences); k = how many of
    // the original's slot runs in this frame come before the logic (default 1)
    if (const char* env = std::getenv("BIFI_FRAMELOG_FORCE")) {
        std::string list = env;
        for (std::size_t pos = 0; pos < list.size();) {
            const std::size_t end = std::min(list.find(',', pos), list.size());
            if (end > pos) {
                const std::string item = list.substr(pos, end - pos);
                const std::size_t colon = item.find(':');
                force_list_[std::stol(item.substr(0, colon))] =
                    colon == std::string::npos ? 1 : std::stoi(item.substr(colon + 1));
            }
            pos = end + 1;
        }
    }
}

FrameReplay::~FrameReplay()
{
    std::fprintf(stderr, "Bildvergleich: %ld Datensätze, %ld Bilder, davon %ld verglichen "
                         "(%ld mit Maus-Zeitscheibe, ohne Eingabefelder), %ld mit Unterschieden (%ld Bytes); "
                         "Mausaufrufe nur im Original %ld, nur im Port %ld; Zeitscheibe bei eingefrorenem Cursor "
                         "in %ld Bildern nachgebildet, Zeitscheibe am Bildanfang in %ld\n",
                 recs_, frames_, compared_, compared_slot_, frames_diff_, bytes_diff_, skipped_, extra_,
                 frozen_frames_, forced_frames_);
}

std::size_t FrameReplay::data_size(std::uint32_t tag)
{
    switch (tag) {
    case 1: return kFrameData;
    case 6: return 0x30;
    case 7: return 4;
    case 8: return 0x10;
    case 9: return 2;
    default: return 0;
    }
}

bool FrameReplay::read(std::ifstream& in, Rec& r, bool with_data)
{
    std::uint8_t h[40];
    if (!in.read(reinterpret_cast<char*>(h), sizeof h))
        return false;
    r.tag = static_cast<std::uint32_t>(h[0] | h[1] << 8 | h[2] << 16 | h[3] << 24);
    r.count = 0;
    for (int i = 7; i >= 0; --i)
        r.count = r.count << 8 | h[4 + i];
    for (int i = 0; i < 14; ++i)
        r.regs[i] = static_cast<std::uint16_t>(h[12 + 2 * i] | h[13 + 2 * i] << 8);
    if (r.tag < 1 || r.tag > 10)
        throw std::runtime_error("Bildaufzeichnung: unbekannte Kennung " + std::to_string(r.tag));
    const std::size_t n = data_size(r.tag);
    if (r.tag == 1 && !with_data) {
        r.data.clear();
        return static_cast<bool>(in.seekg(static_cast<std::streamoff>(n), std::ios::cur));
    }
    r.data.resize(n);
    return n == 0 || static_cast<bool>(in.read(reinterpret_cast<char*>(r.data.data()), static_cast<std::streamsize>(n)));
}

bool FrameReplay::from_slot(const Rec& r, bool& in_run)
{
    if (r.tag == 9) {
        in_run = !(r.data[1] & 0x80); // frozen: the slot only counts
        return false;
    }
    if (r.tag != 2 && r.tag != 3)
        return false;
    const bool slot = in_run;
    if (r.tag == 3)
        in_run = false;
    return slot;
}

void FrameReplay::print(const Rec& r) const
{
    if (!rng_listing())
        return;
    const auto& d = r.data;
    auto w = [&d](int o) { return static_cast<unsigned>(d[static_cast<std::size_t>(o)] | d[static_cast<std::size_t>(o) + 1] << 8); };
    if (r.tag == 6) {
        // rnd_between (near, 181E) called from ani_frame_duration (16AE): its return 16F1… at
        // +0Ch, the caller's object a at +18h (far); other callers: other layouts
        std::fprintf(stderr, "RNG Bild %ld Original %04X:%04X (%u, %u) [%04X] a=%04X:%04X\n", frames_, w(2), w(0),
                     w(4), w(6), w(12), w(26), w(24));
    } else if (r.tag == 8) {
        std::fprintf(stderr, "TRACE Bild %ld Original bei %04X:%04X von %04X:%04X: %04X %04X %04X %04X\n", frames_,
                     r.regs[0], r.regs[1], w(2), w(0), w(4), w(6), w(8), w(10));
    }
}

bool FrameReplay::next(std::uint32_t tag)
{
    for (;;) {
        if (!have_) {
            if (!read(in_, cur_, true))
                throw FatalExit(""); // end of the recording: XP01 ends normally
            ++recs_;
            have_ = true;
        }
        std::uint32_t t = cur_.tag;
        if (t == 6 || t == 8 || t == 10) { // keys (10): taken by look_ahead
            print(cur_);
            have_ = false;
            continue;
        }
        const bool slot = from_slot(cur_, main_run_);
        if (t == 9) { // frozen ticks: taken by look_ahead
            have_ = false;
            continue;
        }
        if (t == 2 || t == 3) {
            if (slot) {
                slot_ran_ = true;
                have_ = false;
                continue;
            }
            t += 2; // synchronous input_tick: values like input_reset
        }
        if (t == tag) {
            if (std::getenv("BIFI_FRAMELOG_DEBUG"))
                std::fprintf(stderr, "DBG Bild %ld Kennung %u (Datensatz %llu)\n", frames_, tag,
                             static_cast<unsigned long long>(cur_.count));
            have_ = false;
            return true;
        }
        if (tag == 1 || tag == 7) { // the original made a synchronous call more
            if (skipped_++ < 20 || rng_listing())
                std::fprintf(stderr, "Bildvergleich: Bild %ld: Original bei %04X:%04X (Kennung %u), Port nicht\n",
                             frames_, cur_.regs[0], cur_.regs[1], cur_.tag);
            have_ = false;
            continue;
        }
        if (extra_++ < 20 || rng_listing())
            std::fprintf(stderr, "Bildvergleich: Bild %ld: Port bei Kennung %u, Original nicht\n", frames_, tag);
        return false;
    }
}

// From the current frame record to the next: ticks of slot runs while the cursor was frozen,
// minus what is still unconsumed in DS:03B8 at the next frame (catching up happens later).
void FrameReplay::look_ahead()
{
    std::uint32_t ticks = 0;
    bool slot_read = false; // a slot run (not frozen) read the mouse in this frame
    bool in_run = false;    // tags 2/3 belong to a slot run (as from_slot)
    bool catch_up = false;  // a synchronous input_tick follows a frozen slot run in this frame
    std::uint32_t late = 0;
    bool after_reset = false;
    std::uint32_t caught = 0; // ticks before the catching up
    force_ticks_ = 0;
    force_runs_ = 1;
    run_ticks_.clear();
    while (!look_eof_) {
        if (!look_have_) {
            if (!read(look_in_, look_, true)) {
                look_eof_ = true;
                break;
            }
            look_have_ = true;
        }
        if (look_.count <= frame_count_) {
            look_have_ = false;
            continue;
        }
        // input_reset clears DS:03B8/0466: frozen ticks before a reset of the game (4/5 not
        // followed by a synchronous input_tick, i.e. not the catching up itself) are lost
        if (after_reset && look_.tag != 5 && look_.tag != 6 && look_.tag != 8 && look_.tag != 10) {
            after_reset = false;
            if (look_.tag != 2)
                ticks = 0;
        }
        if (look_.tag == 4)
            after_reset = true;
        if (look_.tag == 10)
            keys_.push_back(look_.regs[2]);
        if (look_.tag == 1) {
            // still pending at the next frame (counted, not caught up): at the frame end
            const std::uint16_t pending = static_cast<std::uint16_t>(look_.data[0x3B8] | look_.data[0x3B9] << 8);
            late = std::min<std::uint32_t>(ticks, pending);
            ticks -= late;
            break;
        }
        if (look_.tag == 9 && (look_.data[1] & 0x80))
            ticks += look_.regs[2];
        if (look_.tag == 9)
            in_run = !(look_.data[1] & 0x80);
        else if ((look_.tag == 2 || look_.tag == 3) && !in_run && ticks && !catch_up) {
            catch_up = true;
            caught = ticks;
            ticks = 0;
        }
        if (look_.tag == 3)
            in_run = false;
        // The slot read the mouse and the game reset the input within the same frame
        // (input_reset after a click): it handled the click in this frame.
        if (look_.tag == 9 && !(look_.data[1] & 0x80))
            run_ticks_.push_back(look_.regs[2]);
        if (look_.tag == 9 && !(look_.data[1] & 0x80) && !slot_read) {
            slot_read = true;
            force_ticks_ = look_.regs[2];
        } else if (look_.tag == 4 && slot_read) {
            force_ = true;
        }
        look_have_ = false;
    }
    if (slot_read && force_list_.count(frames_)) {
        force_ = true;
        force_runs_ = force_list_[frames_];
    }
    if (!force_)
        force_ticks_ = 0;
    // Caught up in this frame: these ticks count before the first cursor_show/cursor_unfreeze.
    // Ticks still pending at the next frame were counted after the last one: they come at the
    // frame end (next on_frame, before the comparison).
    frozen_ = catch_up ? static_cast<std::uint16_t>(caught + ticks) : 0;
    late_ticks_ = static_cast<std::uint16_t>(late + (catch_up ? 0 : ticks));
}

void FrameReplay::frozen_ticks(Program& x)
{
    if (std::getenv("BIFI_FRAMELOG_DEBUG"))
        std::fprintf(stderr, "DBG Bild %ld frozen_ticks %u 03B8=%u\n", frames_, frozen_, x.ds.u16(0x3B8));
    if (!frozen_)
        return;
    ++frozen_frames_;
    x.ds.set16(0x3B8, static_cast<std::uint16_t>(x.ds.u16(0x3B8) + frozen_));
    x.ds.set16(0x466, static_cast<std::uint16_t>(x.ds.u16(0x466) + frozen_));
    frozen_ = 0;
}

void FrameReplay::on_frame(Program& x)
{
    if (late_ticks_) {
        x.ds.set16(0x3B8, static_cast<std::uint16_t>(x.ds.u16(0x3B8) + late_ticks_));
        x.ds.set16(0x466, static_cast<std::uint16_t>(x.ds.u16(0x466) + late_ticks_));
        late_ticks_ = 0;
    }
    next(1);
    snapshot(x);
    frame_count_ = cur_.count;
    frame_since_slot_ = true;
    const std::vector<std::uint8_t>& orig = cur_.data;
    // Frames whose slot read the mouse are compared without the fields the slot itself writes
    // (input module DS:0380…04FF, mouse position and cursor animation DS:19A8…19BF).
    const bool slot_frame = slot_ran_;
    const bool compare = frames_ > 0;
    slot_ran_ = false;
    if (compare) {
        ++compared_;
        int n = 0;
        std::string list;
        auto diff = [&](const char* fmt, unsigned at, std::uint8_t o, std::uint8_t p) {
            if (n++ < 24) {
                char e[32];
                std::snprintf(e, sizeof e, fmt, at, o, p);
                list += e;
            }
        };
        for (std::uint16_t o = 0; o < kDgroupSize; ++o) {
            if (o >= kCounterBlock && o < kCounterBlock + kCounterBytes)
                continue;
            if (slot_frame && ((o >= 0x380 && o < 0x500) || (o >= 0x19A8 && o < 0x19C0)))
                continue;
            if (x.ds.u8(o) != orig[o])
                diff(" %04X:%02X/%02X", o, orig[o], x.ds.u8(o));
        }
        const std::uint16_t rng = core::ghidra_seg(0x303D);
        for (std::uint16_t i = 0; i < 4; ++i) {
            const std::uint8_t p = x.mem.u8(rng, static_cast<std::uint16_t>(2 + i));
            if (p != orig[kDgroupSize + i])
                diff(" RNG+%u:%02X/%02X", i, orig[kDgroupSize + i], p);
        }
        if (slot_frame)
            ++compared_slot_;
        if (n) {
            ++frames_diff_;
            bytes_diff_ += n;
            std::fprintf(stderr, "Bild %ld%s: %d Bytes verschieden (DS:Adr Original/Port):%s%s\n", frames_,
                         slot_frame ? " (Zeitscheibe)" : "", n, list.c_str(), n > 24 ? " …" : "");
        }
    }
    if (std::getenv("BIFI_FRAMELOG_DEBUG") && x.ds.u8(0x458) != orig[0x458])
        std::fprintf(stderr, "DBG Bild %ld Zeigerpuffer 0458 %02X/%02X\n", frames_, orig[0x458], x.ds.u8(0x458));
    ++frames_;
    for (std::uint16_t o = 0; o < kDgroupSize; ++o)
        x.ds.set8(o, orig[o]);
    for (std::uint16_t i = 0; i < 4; ++i)
        x.mem.set8(core::ghidra_seg(0x303D), static_cast<std::uint16_t>(2 + i), orig[kDgroupSize + i]);
    look_ahead();
    if (force_) {
        // run the port's slot now with the original's values (instead of skipping it), so the
        // click reaches the frame logic as in the original; the regular one stays skipped
        force_ = false;
        ++forced_frames_;
        const std::size_t runs = std::min<std::size_t>(static_cast<std::size_t>(std::max(force_runs_, 1)), run_ticks_.size());
        for (std::size_t i = 0; i < std::max<std::size_t>(runs, 1); ++i) {
            forced_run_ = true;
            x.input_timer_slot(i < run_ticks_.size() ? run_ticks_[i] : force_ticks_);
        }
    }
}

// BIFI_FRAMELOG_SNAP=N:datei[,N:datei…] – 1 MB DOS memory at the entry of frame N (before the
// DGROUP is taken over), followed by the DAC palette, like LOGPOINT SNAP in the original.
void FrameReplay::snapshot(Program& x)
{
    const char* env = std::getenv("BIFI_FRAMELOG_SNAP");
    if (!env)
        return;
    const std::string list = env;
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
            std::fwrite(x.dac.data(), 1, x.dac.size(), f); // then the DAC (768 bytes, 6 bit) like LOGPOINT SNAP
            std::fclose(f);
        }
    }
}

void FrameReplay::sync_rng(Program& x)
{
    if (!next(7))
        return;
    for (std::uint16_t i = 0; i < 4; ++i)
        x.mem.set8(core::ghidra_seg(0x303D), static_cast<std::uint16_t>(2 + i), cur_.data[i]);
}

void FrameReplay::trace(const char* what, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2)
{
    if (rng_listing())
        std::fprintf(stderr, "TRACE Bild %ld Port %s: %04X %04X %04X\n", frames_, what, a0, a1, a2);
}

void FrameReplay::on_rnd(std::uint16_t lo, std::uint16_t hi, core::FarPtr ani)
{
    if (rng_listing())
        std::fprintf(stderr, "RNG Bild %ld Port (%u, %u) a=%04X:%04X\n", frames_, lo, hi, ani.seg, ani.off);
}

bool FrameReplay::slot_begin(bool frozen)
{
    if (std::getenv("BIFI_FRAMELOG_DEBUG"))
        std::fprintf(stderr, "DBG Bild %ld slot frozen=%d since=%d forced=%d\n", frames_, frozen, frame_since_slot_,
                     forced_run_);
    if (forced_run_) {
        forced_run_ = false;
        in_slot_ = true;
        slot_loaded_ = false;
        return true;
    }
    // Frozen: the slot only counts DS:03B8/0466. During game frames the original's counted
    // ticks come from the recording (look_ahead: frozen_ticks, late ticks), so the port's own
    // run would count twice (long frames, e.g. room changes with many frozen runs).
    if (frozen && frame_count_ != 0)
        return false;
    if (frame_since_slot_) {
        frame_since_slot_ = false;
        return false;
    }
    in_slot_ = true;
    slot_loaded_ = false;
    return true;
}

// Next input_tick pair (tag 2, then 3) after the last frame record taken by the main position.
void FrameReplay::slot_load()
{
    slot_loaded_ = true;
    slot_mx_ = slot_my_ = 0;
    Rec r;
    while (!slot_eof_) {
        if (!read(slot_in_, r, false)) {
            slot_eof_ = true;
            break;
        }
        // all input_tick values (slot runs and the synchronous catching up after a frozen
        // slot run): in loops without game_frame the port's slot is the only tick source
        if (r.count <= frame_count_ && frame_count_ != 0)
            continue;
        if (r.tag == 2) {
            slot_mx_ = static_cast<std::int16_t>(r.regs[4]);
            slot_my_ = static_cast<std::int16_t>(r.regs[5]);
        } else if (r.tag == 3) {
            slot_btn_ = r.regs[2];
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
    return {static_cast<std::int16_t>(cur_.regs[4]), static_cast<std::int16_t>(cur_.regs[5])};
}

std::uint16_t FrameReplay::buttons()
{
    if (in_slot_) {
        if (!slot_loaded_)
            slot_load();
        return slot_btn_;
    }
    return next(5) ? cur_.regs[2] : 0;
}

std::uint16_t FrameReplay::key_peek() const { return keys_.empty() ? 0 : keys_.front(); }

std::uint16_t FrameReplay::key_get()
{
    if (keys_.empty())
        return 0;
    const std::uint16_t k = keys_.front();
    keys_.pop_front();
    if (std::getenv("BIFI_FRAMELOG_DEBUG"))
        std::fprintf(stderr, "DBG Bild %ld Taste %04X\n", frames_, k);
    return k;
}

std::pair<std::int16_t, std::int16_t> Program::replay_mickeys() const { return replay->mickeys(); }
std::uint16_t Program::replay_buttons() const { return replay->buttons(); }

} // namespace bifi::engine
