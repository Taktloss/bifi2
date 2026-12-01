// Bi-Fi 2 source port – virtual file system of the emulated DOS: the game directory consists
// of the entries of the user's BIFI.PAK (read only) and a user directory for files the game
// writes (SAVEGAME.SAV/.CFG, statistics). Original files are never copied.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bifi::data {
class PakArchive;
}

namespace bifi::core {

class Vfs {
public:
    // Emulated program directory; DOS paths are resolved relative to it.
    static constexpr const char* kProgramDir = "C:\\BIFI2\\";

    Vfs(std::shared_ptr<const data::PakArchive> pak, std::filesystem::path user_dir);

    // DOS path -> key ("RESOURCE\BFROOM.DAT"): upper case, '\', relative to the program dir.
    static std::string key(std::string_view dos_path);

    bool exists(std::string_view dos_path) const;
    std::optional<std::vector<std::uint8_t>> read(std::string_view dos_path) const;
    // Files written by the game go to the user directory (only the file name is kept).
    bool write(std::string_view dos_path, const std::vector<std::uint8_t>& data);
    // Delete a file the game wrote (user directory). Files of the PAK cannot be deleted.
    enum class RemoveResult { Removed, NotFound, ReadOnly };
    RemoveResult remove(std::string_view dos_path);
    // Contents that replace a file for this run only (read takes them first, nothing is
    // written); used for options such as the sound card type (not original behaviour).
    void overlay(std::string_view dos_path, std::vector<std::uint8_t> data);

private:
    std::shared_ptr<const data::PakArchive> pak_;
    std::filesystem::path user_dir_;
    mutable std::map<std::string, std::vector<std::uint8_t>> cache_;
    std::map<std::string, std::vector<std::uint8_t>> overlay_;
};

} // namespace bifi::core
