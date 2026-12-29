// Bi-Fi 2 source port – folders for the menu's own folder page (usable with a game controller).
// Docs: docs/modules/settings.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace bifi::platform {

std::string path_text(const std::filesystem::path& p); // UTF-8

struct Place {
    std::string label;
    std::filesystem::path path;
};

// Starting points: folder used so far (if it exists), personal folders, drives.
std::vector<Place> folder_places(const std::filesystem::path& current);

// Subfolders sorted by name, without hidden ones. False if the folder cannot be read.
bool list_folders(const std::filesystem::path& dir, std::vector<std::filesystem::path>& out);

} // namespace bifi::platform
