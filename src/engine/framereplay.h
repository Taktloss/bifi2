// Bi-Fi 2 source port – frame-by-frame comparison with a recording of the original
// (development aid, not original). Docs: docs/TESTING.md (Bildweiser Vergleich).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "core/dosmem.h"

namespace bifi::engine {

class Program;

// Reads a logpoint file of the patched DOSBox-X (tools/dbx/framelog.py) record by record:
// u32 tag, u64 counter, 14 × u16 registers (CS IP AX BX CX DX SI DI BP SP DS ES SS FL), data.
//   tag 1  XP01 19B6:01E9 game_frame entry, data = DGROUP DS:0000…302F, then the game RNG
//          state 303D:0002 (4 bytes in the code segment, GAMELOGIC.md)
//   tag 2  after INT 33h/0Bh in input_tick (2819:0D8D): CX, DX
//   tag 3  after INT 33h/05h in input_tick (2819:0D9C): AX
//          input_tick runs in the timer slot or synchronously from cursor_show/
//          cursor_unfreeze. A slot run starts with tag 9 (not frozen), a synchronous call
//          does not pass 2819:0D22: a pair 2/3 right after such a tag 9 is the slot's. (The
//          stack does not tell them apart: in the options menu the slot runs on the program
//          stack, later on the callback stack.)
//   tag 4  after INT 33h/0Bh in input_init/input_reset (2819:0CAC, 159F): CX, DX
//   tag 5  after INT 33h/05h in input_reset (2819:15A6): AX
//   tag 6  rnd_range entry 303D:0024 (optional), data = 30h bytes from SS:SP (return address,
//          lo, hi, …; from 13F7:16AE ani_frame_duration the ANI object at +18h)
//   tag 7  sync point after a timing loop that draws random numbers (XP01 1C5E:0699, end of
//          the options menu's dissolve loop), data = RNG state 303D:0002: the number of draws
//          depends on the CPU speed, so the port takes the state over there (sync_rng)
//   tag 8  calls at --trace addresses (optional), data = 10h bytes from SS:SP
//   tag 9  timer slot input_timer_slot after its counters (2819:0D22): AX = ticks, data =
//          DS:03B6 (bit 15 = cursor frozen: the slot only counts DS:03B8/0466)
// At each game_frame the port compares its DGROUP with the original's (without the counter
// block DS:1CE8…1CFF) and the RNG state, then takes both over, so every difference shows
// the frame in which it arises. Frames during which the original's timer slot read the mouse
// (tags 2/3 of a slot run) are taken over without comparison. The port's slot is
// skipped once after each game_frame (its effects come with the next DGROUP); in loops
// without game_frame (menus) it runs and gets the original's input_tick values (tags 2/3,
// slot and synchronous) in order, read by a second file position after the last frame. Slot runs of the original while the cursor was
// frozen (tag 9 with bit 15) only count ticks; their effect matters within the frame (the
// next cursor_show/cursor_unfreeze catches up: input_tick, input_reset, and so the mouse
// button). A third file position looks ahead to the next frame record and collects these
// ticks; the port adds them at its first cursor_show/cursor_unfreeze of the frame
// (frozen_ticks). Synchronous mouse calls (tags 4/5 and synchronous 2/3) return
// the original's values in order. End of the file ends XP01 (FatalExit "").
class FrameReplay {
public:
    explicit FrameReplay(const std::string& path);
    ~FrameReplay();

    void on_frame(Program& x);
    std::pair<std::int16_t, std::int16_t> mickeys();
    std::uint16_t buttons();
    void on_rnd(std::uint16_t lo, std::uint16_t hi, core::FarPtr ani);
    void sync_rng(Program& x);
    void trace(const char* what, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2);
    // Input timer slot: false = skip it; otherwise mouse calls up to slot_end are slot calls.
    bool slot_begin();
    void slot_end() { in_slot_ = false; }
    // cursor_show/cursor_unfreeze: adds the ticks the original's slot counted while the
    // cursor was frozen in this frame to DS:03B8/0466 (once per frame).
    void frozen_ticks(Program& x);

    static constexpr std::uint16_t kDgroupSize = 0x3030, kFrameData = kDgroupSize + 4;

private:
    struct Rec {
        std::uint32_t tag = 0;
        std::uint64_t count = 0;
        std::uint16_t regs[14]{};
        std::vector<std::uint8_t> data;
    };
    static std::size_t data_size(std::uint32_t tag);
    // One record; data only if `with_data` (else skipped). false at the end of the file.
    static bool read(std::ifstream& in, Rec& r, bool with_data);
    // Tags 2/3: of a slot run (after tag 9 not frozen)? `in_run` is the state per position.
    static bool from_slot(const Rec& r, bool& in_run);
    // Next main record the port asks for (1, 4, 5, 7; 2/3 synchronous count as 4/5).
    bool next(std::uint32_t tag);
    void print(const Rec& r) const; // tags 6/8 with BIFI_FRAMELOG_RNG
    void slot_load();
    void look_ahead();
    void snapshot(Program& x);

    std::ifstream in_, slot_in_, look_in_;
    Rec cur_, look_;
    bool have_ = false, look_have_ = false, look_eof_ = false;
    bool main_run_ = false; // from_slot state of the main position
    std::uint64_t frame_count_ = 0;
    std::uint16_t frozen_ = 0; // ticks to add in this frame
    bool frame_since_slot_ = false, in_slot_ = false, slot_loaded_ = false, slot_eof_ = false,
         slot_ran_ = false;
    std::int16_t slot_mx_ = 0, slot_my_ = 0;
    std::uint16_t slot_btn_ = 0;
    long recs_ = 0, frames_ = 0, compared_ = 0, frames_diff_ = 0, bytes_diff_ = 0, skipped_ = 0,
         extra_ = 0, frozen_frames_ = 0;
};

} // namespace bifi::engine
