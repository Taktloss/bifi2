// Bi-Fi 2 source port – runs the ported XP01 on the logic thread of a core::Machine.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "core/machine.h"
#include "core/vfs.h"

namespace bifi::engine {

// Scripted input (tests, recordings): event at virtual time `t` (seconds since start).
// MouseMove values are host window pixels like the frontend delivers them.
struct ScriptedInput {
    double t = 0;
    core::InputEvent ev{};
    bool moveto = false; // development aid: drive the game cursor to (ev.a, ev.b)
    int zone = -1;       // development aid: click the zone with this code (+10h); −2 = list zones
};
// Text format, one event per line ('#' comments): "T move DX DY", "T down B", "T up B",
// "T key SCANCODE" (press and release 0.05 s later), "T keydown SC", "T keyup SC",
// "T moveto X Y" (not original: mickeys in a closed loop until the game's own cursor position
// is X, Y – like tools/dbx/dbx.py moveto; for comparisons with the original),
// "T click CODE" (not original: hex zone code as in the zone list DS:0496 entry +10h, e.g.
// 8005 = room object 5, 101 = panel verb; moveto to the zone's centre, then button 0 down for
// 4 frames and up; skipped with a message on stderr when no active zone has that code),
// "T zones" (not original: print the active zones – code, x, y, width, height – to stderr).
std::vector<ScriptedInput> parse_input_script(const std::string& text);

constexpr int kEntryDefault = 0x10000; // the room's first exit

struct RunOptions {
    int room = 1;            // development mode: room to enter; 0 = real start (xp01_main)
    int entry = kEntryDefault; // DS:200A at the start: exit id through which the room is entered
    // Host mouse motion (window pixels) → mickeys, as the DOSBox-X mouse driver with its
    // defaults (the game never changes ratio or sensitivity, INT 33h 0Fh/1Ah): 1 mickey per
    // window pixel, motions over 1 pixel times the sensitivity factor (docs/modules/input.md).
    // mouse_scale: additional factor (not original), 1 = as DOSBox-X.
    double mouse_scale = 1;
    // Not original behaviour: calls into unported functions (room handlers, …) return 0
    // instead of stopping, so rooms can be explored before their modules are ported.
    bool lenient = false;
    // Sound card present (PSMCFG4.DAT decides which modules sys_init loads); false = like the
    // original without a card (detection 2975:0343 > FFh).
    bool sound = true;
    // Sound card type for this run (PSMCFG4.DAT +22h as PSMCFG4.EXE writes it: 0 SB 1.x,
    // 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo, 5 SB compatible); −1 = from the file.
    int card = -1;
    std::function<void(const std::string&)> on_unported; // with `lenient`
    std::function<void(int room)> on_room;                // room entered (log)
    std::vector<ScriptedInput> script;                    // injected in addition to host input
    // Command-line arguments of the program (BIFI.BAT passes %1…%5 to XP00 and XP01), e.g.
    // "/JUKEBOX"; become the PSP command tail and argv (__setargv).
    std::vector<std::string> args;
};

// Development mode (not original code): XP01 is loaded like DOS does, sys_init and the
// ported start of xp01_main run, then one room is entered and driven by the generic part of
// the room handlers (room_enter, room_setup, room_show, input/frame loop) – see
// docs/modules/runner.md. Throws on calls into functions that are not ported yet.
void run_room_dev(core::Machine& m, core::Vfs& vfs, const RunOptions& opt);

// XP00 loaded like DOS does, xp00_main (system start, intro, menu, jukebox); result =
// errorlevel. Environment BIFI_DUMP_SYSINIT=file: only the system start, 1 MiB memory dumped.
int run_xp00_dev(core::Machine& m, core::Vfs& vfs, const RunOptions& opt);
// BIFI.BAT flow: XP00, at errorlevel 0 XP01 (run_room_dev) with fresh memory.
int run_bifi_bat(core::Machine& m, core::Vfs& vfs, const RunOptions& opt);

} // namespace bifi::engine
