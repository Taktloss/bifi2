// Bi-Fi 2 source port – frame-by-frame comparison with a recording of the original
// (development aid, not original). Docs: docs/TESTING.md (Bildweiser Vergleich).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <deque>
#include <fstream>
#include <map>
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
//   tag 10 a key taken from the keyboard ring (kbd_get 2819:0837, kbd_wait 080C): AX = BIOS
//          key word. The ring (CS:06D0) is not in DGROUP: the port's peek/get serve the keys
//          the original took in this frame (collected by look_ahead) instead of its own ring.
//          Simplification: a key is visible from the frame start, also to peeks the original
//          made before it arrived; the DGROUP comparison would show such a case.
// At each game_frame the port compares its DGROUP with the original's (without the counter
// block DS:1CE8…1CFF) and the RNG state, then takes both over, so every difference shows
// the frame in which it arises. Frames during which the original's timer slot read the mouse
// (tags 2/3 of a slot run) are compared without the fields the slot writes itself (input
// module DS:0380…04FF, DS:19A8…19BF) and reported as "Bild N (Zeitscheibe)". The port's slot is
// skipped once after each game_frame (its effects come with the next DGROUP); in loops
// without game_frame (menus) it runs and gets the original's input_tick values (tags 2/3,
// slot and synchronous) in order, read by a second file position after the last frame.
// Slot runs of the original while the cursor was frozen (tag 9 with bit 15) only count ticks;
// the next cursor_show/cursor_unfreeze catches up (input_tick, input_reset, and so the mouse
// button). A third file position looks ahead to the next frame record and collects these
// ticks: if the original caught up in this frame (a synchronous input_tick follows), the port
// adds them at its first cursor_show/cursor_unfreeze of the frame (frozen_ticks), else at the
// frame end. Ticks before an input_reset of the game (4/5 not followed by the synchronous
// input_tick) are dropped (the reset clears the counters). The port's own slot does not run
// while frozen during game frames (it would count twice). If a slot run of the original read the mouse and the game called input_reset
// later in the same frame, it handled a click within the frame: the port then runs its slot at
// the frame start with the original's values instead of skipping it; the same for the frames
// in BIFI_FRAMELOG_FORCE (an earlier run found that the original's slot ran before the frame
// logic used the mouse there, tools/dbx/framereplay_force.py; an entry N:k runs the first k
// of the original's slot runs of that frame, for frames where a later run moved the mouse or
// read the button). Synchronous mouse calls
// (tags 4/5 and synchronous 2/3) return the original's values in order. End of the file ends
// XP01 (FatalExit "").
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
    bool slot_begin(bool frozen);
    void slot_end() { in_slot_ = false; }
    // cursor_show/cursor_unfreeze: adds the ticks the original's slot counted while the
    // cursor was frozen in this frame to DS:03B8/0466 (once per frame).
    void frozen_ticks(Program& x);
    // Keyboard ring (tag 10): next key of this frame without / with taking it, else 0.
    std::uint16_t key_peek() const;
    std::uint16_t key_get();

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
    std::uint16_t frozen_ = 0;     // ticks to add at the first cursor_show/unfreeze
    std::uint16_t late_ticks_ = 0; // ticks to add at the frame end (not caught up in it)
    // The original's slot read a click that the frame handled itself (input_reset after it):
    // the port runs its slot at the frame start with these ticks (look_ahead, on_frame).
    bool force_ = false, forced_run_ = false;
    std::uint16_t force_ticks_ = 0;
    std::map<long, int> force_list_; // BIFI_FRAMELOG_FORCE: frame → slot runs before the logic
    int force_runs_ = 1;
    std::vector<std::uint16_t> run_ticks_; // ticks of the original's slot runs (not frozen) in this frame
    bool frame_since_slot_ = false, in_slot_ = false, slot_loaded_ = false, slot_eof_ = false,
         slot_ran_ = false;
    std::int16_t slot_mx_ = 0, slot_my_ = 0;
    std::uint16_t slot_btn_ = 0;
    std::deque<std::uint16_t> keys_; // tag 10 of the current frame (look_ahead)
    long recs_ = 0, frames_ = 0, compared_ = 0, frames_diff_ = 0, bytes_diff_ = 0, skipped_ = 0,
         extra_ = 0, frozen_frames_ = 0, forced_frames_ = 0, compared_slot_ = 0;
};

} // namespace bifi::engine
