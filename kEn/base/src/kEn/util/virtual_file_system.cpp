#include "virtual_file_system.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>

#include <kEn/core/assert.hpp>
#include <kEn/core/executable.hpp>
#include <kEn/core/log.hpp>
#include <kEn/util/utf8_path.hpp>

namespace kEn {

namespace {

constexpr const char* kAssetDirectory = "assets";

bool file_exists(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::is_regular_file(path, error);
}

bool directory_exists(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::is_directory(path, error);
}

/** @brief Returns true if a normalised path stays inside the directory it is appended to. */
bool stays_inside(const std::filesystem::path& path) {
  return !path.has_root_path() && (path.empty() || *path.begin() != "..");
}

std::filesystem::path make_absolute(const std::filesystem::path& path) {
  std::error_code error;
  const std::filesystem::path result = std::filesystem::absolute(path, error);
  return (error ? path : result).lexically_normal();
}

}  // namespace

std::optional<std::string> VirtualFile::read() const {
  if (is_embedded()) {
    return std::string(content_);
  }

  std::ifstream file(disk_path_, std::ios::binary);
  if (!file) {
    return std::nullopt;
  }
  std::string content{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  if (file.bad()) {
    return std::nullopt;
  }
  return content;
}

void VirtualFileSystem::mount(const std::filesystem::path& directory) {
  const std::filesystem::path absolute = make_absolute(directory);
  if (!directory_exists(absolute)) {
    KEN_CORE_WARN("Mounted a directory that does not exist: {}", util::path_to_utf8(absolute));
  }
  mounts_.push_back({.directory = absolute, .files = {}});
}

void VirtualFileSystem::mount(std::span<const EmbeddedFile> files) {
  mounts_.push_back({.directory = {}, .files = files});
}

void VirtualFileSystem::mount_application_assets() {
  const std::filesystem::path beside_executable = executable_directory() / kAssetDirectory;
  const std::filesystem::path in_working_dir    = make_absolute(kAssetDirectory);

  std::error_code error;
  if (directory_exists(in_working_dir) && !std::filesystem::equivalent(beside_executable, in_working_dir, error)) {
    mounts_.push_back({.directory = in_working_dir, .files = {}, .deprecated = true});
  }
  if (directory_exists(beside_executable)) {
    mount(beside_executable);
  }
}

std::optional<VirtualFile> VirtualFileSystem::find(const std::filesystem::path& path) const {
  return find_below(mounts_.size(), path, Source::Any);
}

std::optional<VirtualFile> VirtualFileSystem::find_overridden(const VirtualFile& file) const {
  if (file.path_.is_absolute()) {
    return std::nullopt;
  }
  KEN_CORE_ASSERT(file.mount_ < mounts_.size(), "The file comes from another file system");
  return find_below(file.mount_, file.path_, Source::Any);
}

std::filesystem::path VirtualFileSystem::disk_path(const std::filesystem::path& path) const {
  if (path.is_absolute()) {
    return path;
  }

  const std::filesystem::path normal = path.lexically_normal();
  if (const auto file = find_below(mounts_.size(), normal, Source::Disk)) {
    return file->disk_path();
  }
  if (!normal.empty() && *normal.begin() == kAssetDirectory) {
    if (const auto file = find_below(mounts_.size(), normal.lexically_relative(kAssetDirectory), Source::Disk)) {
      return file->disk_path();
    }
  }
  return path;
}

std::optional<VirtualFile> VirtualFileSystem::find_below(std::size_t count, const std::filesystem::path& path,
                                                         Source source) const {
  VirtualFile result;
  result.path_ = path.lexically_normal();

  if (path.is_absolute()) {
    if (!file_exists(result.path_)) {
      return std::nullopt;
    }
    result.disk_path_ = result.path_;
    return result;
  }

  if (!stays_inside(result.path_)) {
    return std::nullopt;
  }

  const std::string name = util::path_to_utf8(result.path_);
  for (std::size_t i = count; i-- > 0;) {
    const Mount& mount = mounts_[i];
    result.mount_      = i;

    if (mount.directory.empty()) {
      const auto it = std::ranges::find(mount.files, name, &EmbeddedFile::path);
      if (source == Source::Any && it != mount.files.end()) {
        result.content_ = it->content;
        return result;
      }
      continue;
    }

    std::filesystem::path on_disk = (mount.directory / result.path_).lexically_normal();
    if (!file_exists(on_disk)) {
      continue;
    }
    if (mount.deprecated && !std::atomic_ref(mount.warned).exchange(true)) {  // lookups may run in parallel
      KEN_CORE_WARN(
          "Using assets of the working directory ({}), which is deprecated: put them next to the executable or call "
          "Device::files().mount()",
          util::path_to_utf8(mount.directory));
    }
    result.disk_path_ = std::move(on_disk);
    return result;
  }
  return std::nullopt;
}

}  // namespace kEn
