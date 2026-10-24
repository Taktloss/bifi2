// Bi-Fi 2 source port – locating the user's original game files.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>

struct SDL_Window;

namespace bifi::platform {

// Returns the path of BIFI.PAK inside `dir` (file name compared case-insensitively),
// or nothing if the folder does not contain it.
std::optional<std::filesystem::path> find_pak(const std::filesystem::path& dir);

// Shows the system folder picker and waits for the answer (events are pumped
// meanwhile). Returns nothing if the user cancelled.
std::optional<std::filesystem::path> ask_data_folder(SDL_Window* parent,
                                                     const std::filesystem::path& start);

} // namespace bifi::platform
