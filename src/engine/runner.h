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
    // Development aids for scripted play-throughs (not original), see docs/modules/runner.md
    enum class Cmd { Event, MoveTo, Click, Zones, Wait, Choose, Shot, Peek };
    double t = 0;
    core::InputEvent ev{};
    Cmd cmd = Cmd::Event;
    int arg = 0; // Click: zone code, 10000h + N for item N; Choose: option number
    std::string text; // Shot: file name; Choose: text fragment (instead of arg)
};
// Text format, one event per line ('#' comments): "T move DX DY", "T down B", "T up B",
// "T key SCANCODE" (press and release 0.05 s later), "T keydown SC", "T keyup SC".
// Not original, development aids (docs/modules/runner.md):
// "T moveto X Y" – mickeys in a closed loop until the game's own cursor position is X, Y
//   (like tools/dbx/dbx.py moveto; for comparisons with the original);
// "T click CODE" – hex zone code (zone list DS:0496, entry +10h; e.g. C087 room object,
//   101 verb button; iN = inventory item N, scrolled into view first): moveto to the zone's
//   centre, button 0 down for 0.1 s, up;
// "T zones" – print the active zones (code, x, y, width, height) to stderr;
// "T wait" – XP01: hold the rest of the script until the game takes input again (free play
//   or a dialog menu) for 0.25 s; all later times shift by the waiting time;
// "T choose N" – XP01: click option N (1…) of the open dialog menu (or the first option
//   containing the rest of the line as text);
// "T shot FILE" – save the current picture (RunOptions::on_shot);
// "T peek OFF" – print the word DS:OFF (hex) to stderr.
std::vector<ScriptedInput> parse_input_script(const std::string& text);

constexpr int kEntryDefault = 0x10000; // the room's first exit

struct RunOptions {
    int room = 1;            // development mode: room to enter; 0 = real start (xp01_main)
    int entry = kEntryDefault; // DS:200A at the start: exit id through which the room is entered
    // Host mouse motion (window pixels) → mickeys, as the DOSBox-X mouse driver with its
    // defaults (the game never changes ratio or sensitivity, INT 33h 0Fh/1Ah): 1 mickey per
    // window pixel, motions over 1 pixel times the sensitivity factor (docs/modules/input.md).
    // An additional factor (not original) is applied by the frontend (FrontendOptions).
    // Not original behaviour: calls into unported functions (room handlers, …) return 0
    // instead of stopping, so rooms can be explored before their modules are ported.
    bool lenient = false;
    // Sound card present (PSMCFG4.DAT decides which modules sys_init loads); false = like the
    // original without a card (detection 2975:0343 > FFh).
    bool sound = true;
    // Sound card type for this run (PSMCFG4.DAT +22h as PSMCFG4.EXE writes it: 0 SB 1.x,
    // 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo, 5 SB compatible); −1 = from the file.
    int card = -1;
    // Music (PSMCFG4.DAT +16h) and digital sound (+1Ah) for this run: 1 on, 0 off, −1 = from
    // the file (port settings, docs/modules/settings.md).
    int music = -1, digital = -1;
    std::function<void(const std::string&)> on_unported; // with `lenient`
    std::function<void(int room)> on_room;                // room entered (log)
    std::vector<ScriptedInput> script;                    // injected in addition to host input
    std::function<void(const core::Frame&, const std::string&)> on_shot; // script "shot"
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
