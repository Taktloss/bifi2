// Bi-Fi 2 source port – frame-by-frame comparison with a recording of the original
// (development aid, not original). Docs: docs/TESTING.md (Bildweiser Vergleich).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace bifi::engine {

class Program;

// Reads a logpoint file of the patched DOSBox-X (tools/dbx/framelog.py) record by record:
// u32 tag, u64 counter, 14 × u16 registers (CS IP AX BX CX DX SI DI BP SP DS ES SS FL), data.
//   tag 1  XP01 19B6:01E9 game_frame entry, data = DGROUP DS:0000…302F, then the game RNG
//          state 303D:0002 (4 bytes in the code segment, GAMELOGIC.md)
//   tag 2  after INT 33h/0Bh in the timer slot (2819:0D8D)
//   tag 3  after INT 33h/05h in the timer slot (2819:0D9C)
//   tag 4  after INT 33h/0Bh outside it (2819:0CAC input_init, 159F input_reset): CX, DX
//   tag 5  after INT 33h/05h outside it (2819:15A6 input_reset): AX
//   tag 6  rnd_range entry 303D:0024 (optional), data = 8 bytes from SS:SP (return address,
//          lo, hi); with BIFI_FRAMELOG_RNG both sides' calls are listed per frame on stderr
//   tag 7  sync point after a timing loop that draws random numbers (XP01 1C5E:0699, end of
//          the options menu's dissolve loop), data = RNG state 303D:0002: the number of draws
//          depends on the CPU speed, so the port takes the state over there (sync_rng)
// At each game_frame the port compares its DGROUP with the original's (without the counter
// block DS:1CE8…1CFF) and the RNG state, then takes both over, so every difference shows
// the frame in which it arises; frames during which the original's input timer slot (50 Hz)
// ran (tags 2/3 before the record) are taken over without comparison. The port's input slot
// is skipped once after each game_frame (its effects come with the next DGROUP); in loops
// without game_frame (menus) it runs and gets the original's slot values 2/3 in order, read
// by a second file position after the last frame. Tags 4/5 are the values of the port's
// synchronous mouse calls, in order. End of the file ends XP01 (FatalExit "").
class FrameReplay {
public:
    explicit FrameReplay(const std::string& path);
    ~FrameReplay();

    void on_frame(Program& x);
    // Input timer slot: false = skip it; otherwise mouse calls up to slot_end are slot calls.
    bool slot_begin();
    void slot_end() { in_slot_ = false; }
    std::pair<std::int16_t, std::int16_t> mickeys();
    std::uint16_t buttons();
    void on_rnd(std::uint16_t lo, std::uint16_t hi);
    void sync_rng(Program& x);

    static constexpr std::uint16_t kDgroupSize = 0x3030, kFrameData = kDgroupSize + 4;

private:
    // Next record that is not 2/3 and carries `tag`. The number of synchronous mouse calls
    // before a frame depends on timing (loops waiting for the buttons): records 4/5 the port
    // does not ask for are skipped, a call the original did not make gets 0 (false); both
    // counted and reported. At each frame the order is in step again.
    bool next(std::uint32_t tag);

    bool read(std::ifstream& in, std::uint32_t& tag, std::uint64_t& count, std::uint16_t* regs,
              std::vector<std::uint8_t>* data);
    void slot_load();
    void snapshot(Program& x);

    std::ifstream in_, slot_in_;
    std::uint64_t count_ = 0, frame_count_ = 0;
    bool frame_since_slot_ = false, in_slot_ = false, slot_loaded_ = false, slot_eof_ = false;
    std::int16_t slot_mx_ = 0, slot_my_ = 0;
    std::uint16_t slot_btn_ = 0;
    std::uint32_t tag_ = 0;
    std::uint16_t regs_[14]{};
    std::vector<std::uint8_t> data_;
    std::uint8_t rng_[4]{};
    bool have_ = false; // record in tag_/regs_/data_ not yet taken
    long skipped_ = 0, extra_ = 0;
    bool slot_ran_ = false;
    long recs_ = 0, frames_ = 0, compared_ = 0, frames_diff_ = 0, bytes_diff_ = 0;
};

} // namespace bifi::engine
