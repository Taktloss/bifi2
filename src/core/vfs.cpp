// Bi-Fi 2 source port – virtual file system of the emulated DOS.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vfs.h"

#include <algorithm>
#include <cctype>
#include <fstream>

#include "data/pak.h"

namespace bifi::core {

Vfs::Vfs(std::shared_ptr<const data::PakArchive> pak, std::filesystem::path user_dir)
    : pak_(std::move(pak)), user_dir_(std::move(user_dir))
{
}

std::string Vfs::key(std::string_view dos_path)
{
    std::string k(dos_path);
    for (auto& c : k)
        c = c == '/' ? '\\' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::string dir = kProgramDir;
    if (k.rfind(dir, 0) == 0)
        k.erase(0, dir.size());
    else if (k.size() >= 2 && k[1] == ':')
        k.erase(0, 2);
    while (!k.empty() && k[0] == '\\')
        k.erase(0, 1);
    if (k.rfind("BIFI2\\", 0) == 0)
        k.erase(0, 6);
    return k;
}

namespace {
std::string user_file_name(const std::string& key)
{
    auto p = key.rfind('\\');
    return p == std::string::npos ? key : key.substr(p + 1);
}
} // namespace

bool Vfs::exists(std::string_view dos_path) const
{
    std::string k = key(dos_path);
    if (cache_.count(k) || overlay_.count(k))
        return true;
    std::string pak_name = k;
    std::replace(pak_name.begin(), pak_name.end(), '\\', '/');
    if (pak_ && pak_->find(pak_name))
        return true;
    std::error_code ec;
    return std::filesystem::is_regular_file(user_dir_ / user_file_name(k), ec);
}

std::optional<std::vector<std::uint8_t>> Vfs::read(std::string_view dos_path) const
{
    std::string k = key(dos_path);
    if (auto it = overlay_.find(k); it != overlay_.end())
        return it->second;
    // User files first: what the game wrote takes precedence.
    std::ifstream f(user_dir_ / user_file_name(k), std::ios::binary);
    if (f && user_file_name(k) == k)
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (auto it = cache_.find(k); it != cache_.end())
        return it->second;
    std::string pak_name = k;
    std::replace(pak_name.begin(), pak_name.end(), '\\', '/');
    if (pak_) {
        if (const auto* e = pak_->find(pak_name)) {
            auto data = pak_->read(*e);
            cache_[k] = data;
            return data;
        }
    }
    return std::nullopt;
}

bool Vfs::write(std::string_view dos_path, const std::vector<std::uint8_t>& data)
{
    std::error_code ec;
    std::filesystem::create_directories(user_dir_, ec);
    std::ofstream f(user_dir_ / user_file_name(key(dos_path)), std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(f);
}

void Vfs::overlay(std::string_view dos_path, std::vector<std::uint8_t> data)
{
    overlay_[key(dos_path)] = std::move(data);
}

Vfs::RemoveResult Vfs::remove(std::string_view dos_path)
{
    std::string k = key(dos_path);
    std::error_code ec;
    if (user_file_name(k) == k && std::filesystem::is_regular_file(user_dir_ / k, ec)) {
        std::filesystem::remove(user_dir_ / k, ec);
        return ec ? RemoveResult::ReadOnly : RemoveResult::Removed;
    }
    return exists(dos_path) ? RemoveResult::ReadOnly : RemoveResult::NotFound;
}

} // namespace bifi::core
