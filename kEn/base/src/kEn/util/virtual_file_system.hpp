#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/** @file
 *  @ingroup ken
 */

namespace kEn {

/** @brief A file compiled into the program. */
struct EmbeddedFile {
  std::string_view path;    /**< Path inside a @ref VirtualFileSystem, e.g. "shaders/light.glsl". */
  std::string_view content; /**< The whole file. */
};

/** @brief A file found by a @ref VirtualFileSystem. */
class VirtualFile {
 public:
  /** @brief Path inside the file system; absolute for a file outside of it. */
  [[nodiscard]] const std::filesystem::path& path() const { return path_; }

  /** @brief Path on the disk; empty for an embedded file. */
  [[nodiscard]] const std::filesystem::path& disk_path() const { return disk_path_; }

  /** @brief Returns true when the file is compiled into the program. */
  [[nodiscard]] bool is_embedded() const { return disk_path_.empty(); }

  /** @brief Returns the content, or nothing if the file cannot be read. */
  [[nodiscard]] std::optional<std::string> read() const;

  /** @brief Two files are equal when they have the same path and come from the same mount. */
  [[nodiscard]] bool operator==(const VirtualFile& other) const {
    return path_ == other.path_ && mount_ == other.mount_;
  }

 private:
  friend class VirtualFileSystem;
  VirtualFile() = default;

  std::filesystem::path path_;
  std::filesystem::path disk_path_;
  std::string_view content_;
  std::size_t mount_ = 0;
};

/**
 * @brief Layers directories and embedded files on top of each other, so that one can replace files of another.
 *
 * A path such as "shaders/light.glsl" is looked up in every mount, the last one first. Absolute paths name files on the
 * disk directly; relative ones cannot leave a mount with "..". Use the exact case: embedded files are case-sensitive,
 * and so are most disks outside of Windows.
 *
 * @code{.cpp}
 * device.files().mount("C:/project/assets");  // its files now win over those next to the executable
 * @endcode
 *
 * @note Not thread-safe while something is being mounted.
 */
class VirtualFileSystem {
 public:
  /** @brief Adds the files of a directory on top of all others. A relative path is resolved immediately. */
  void mount(const std::filesystem::path& directory);

  /** @brief Adds embedded files on top of all others; they must outlive the file system. */
  void mount(std::span<const EmbeddedFile> files);

  /**
   * @brief Mounts the directory @c assets next to the executable, if there is one.
   *
   * Below it, @c assets of the working directory is mounted when that is another directory. This is deprecated: a
   * warning is logged when a file is taken from there. Mount the directory explicitly instead.
   */
  void mount_application_assets();

  /** @brief Returns the file at @p path from the topmost mount that has it. */
  [[nodiscard]] std::optional<VirtualFile> find(const std::filesystem::path& path) const;

  /**
   * @brief Returns the file that @p file hides: the one with the same path in the next mount below.
   *
   * @param file A file found by this file system, not by another one.
   */
  [[nodiscard]] std::optional<VirtualFile> find_overridden(const VirtualFile& file) const;

  /**
   * @brief Returns where a file is on the disk, for libraries that open files themselves.
   *
   * A leading "assets/" is ignored, so paths relative to the parent of the asset directory work as well.
   * Embedded files are skipped, even if they hide the file: use @ref find() to get those.
   *
   * @return An absolute path, or @p path unchanged if no mounted directory has the file.
   */
  [[nodiscard]] std::filesystem::path disk_path(const std::filesystem::path& path) const;

 private:
  struct Mount {
    std::filesystem::path directory;  // empty for embedded files
    std::span<const EmbeddedFile> files;
    bool deprecated     = false;
    mutable bool warned = false;
  };

  enum class Source : unsigned char { Any, Disk };

  /** @brief Searches the first @p count mounts from the top. */
  [[nodiscard]] std::optional<VirtualFile> find_below(std::size_t count, const std::filesystem::path& path,
                                                      Source source) const;

  std::vector<Mount> mounts_;  // the last one wins
};

}  // namespace kEn
