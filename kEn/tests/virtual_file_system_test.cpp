#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <kEn/core/core.hpp>
#include <kEn/core/executable.hpp>
#include <kEn/util/utf8_path.hpp>
#include <kEn/util/virtual_file_system.hpp>

#include "temporary_directory.hpp"

namespace {

constexpr std::array kEmbedded = {
    kEn::EmbeddedFile{.path = "shaders/light.glsl", .content = "embedded light"},
    kEn::EmbeddedFile{.path = "shaders/sub/other.glsl", .content = "embedded other"},
};

std::optional<std::string> read(const kEn::VirtualFileSystem& files, const std::filesystem::path& path) {
  const auto file = files.find(path);
  return file ? file->read() : std::nullopt;
}

/** @brief Restores the working directory. */
class WorkingDirectory {
 public:
  explicit WorkingDirectory(const std::filesystem::path& path) : previous_(std::filesystem::current_path()) {
    std::filesystem::current_path(path);
  }
  ~WorkingDirectory() { std::filesystem::current_path(previous_); }
  DELETE_COPY_MOVE(WorkingDirectory);

 private:
  std::filesystem::path previous_;
};

TEST(VirtualFileSystem, TheLastMountWins) {
  const TemporaryDirectory below;
  const TemporaryDirectory above;
  below.write("shaders/light.glsl", "below");
  below.write("only_below.txt", "x");
  above.write("shaders/light.glsl", "above");

  kEn::VirtualFileSystem files;
  files.mount(kEmbedded);
  EXPECT_EQ(read(files, "shaders/light.glsl"), "embedded light");
  EXPECT_TRUE(files.find("shaders/light.glsl")->is_embedded());

  files.mount(below.path());
  files.mount(above.path());
  EXPECT_EQ(read(files, "shaders/light.glsl"), "above");
  EXPECT_EQ(read(files, "only_below.txt"), "x");
  EXPECT_EQ(read(files, "shaders/sub/other.glsl"), "embedded other");
  EXPECT_FALSE(files.find("missing.txt").has_value());
  EXPECT_FALSE(files.find("shaders").has_value());  // a directory is not a file
}

TEST(VirtualFileSystem, PathsAreNormalised) {
  kEn::VirtualFileSystem files;
  files.mount(kEmbedded);
  EXPECT_EQ(read(files, "shaders/sub/../light.glsl"), "embedded light");
  EXPECT_EQ(files.find("./shaders//light.glsl"), files.find("shaders/light.glsl"));
}

TEST(VirtualFileSystem, RelativePathsCannotLeaveAMount) {
  const TemporaryDirectory directory;
  directory.write("secret.txt", "x");
  directory.write("assets/inside.txt", "y");

  kEn::VirtualFileSystem files;
  files.mount(directory.path() / "assets");
  EXPECT_FALSE(files.find("../secret.txt").has_value());
  EXPECT_FALSE(files.find("sub/../../secret.txt").has_value());
  EXPECT_FALSE(files.find("../assets/inside.txt").has_value());
  EXPECT_EQ(files.disk_path("../secret.txt"), "../secret.txt");
  EXPECT_EQ(read(files, "sub/../inside.txt"), "y");
}

TEST(VirtualFileSystem, DiskPathSkipsEmbeddedFilesThatHideAFile) {
  const TemporaryDirectory directory;
  directory.write("shaders/light.glsl", "disk");

  kEn::VirtualFileSystem files;
  files.mount(directory.path());
  files.mount(kEmbedded);
  EXPECT_EQ(read(files, "shaders/light.glsl"), "embedded light");
  EXPECT_EQ(files.disk_path("shaders/light.glsl"), (directory.path() / "shaders/light.glsl").lexically_normal());
}

TEST(VirtualFileSystem, OverriddenFilesAreFoundMountByMount) {
  const TemporaryDirectory middle;
  const TemporaryDirectory top;
  middle.write("shaders/light.glsl", "middle");
  top.write("shaders/light.glsl", "top");

  kEn::VirtualFileSystem files;
  files.mount(kEmbedded);
  files.mount(middle.path());
  files.mount(top.path());

  auto file = files.find("shaders/light.glsl");
  ASSERT_TRUE(file);
  file = files.find_overridden(*file);
  ASSERT_TRUE(file);
  EXPECT_EQ(file->read(), "middle");
  file = files.find_overridden(*file);
  ASSERT_TRUE(file);
  EXPECT_EQ(file->read(), "embedded light");
  EXPECT_FALSE(files.find_overridden(*file).has_value());
}

TEST(VirtualFileSystem, DiskPathsAreAbsoluteAndMayStartWithAssets) {
  const TemporaryDirectory directory;
  directory.write("models/cube.obj", "x");

  kEn::VirtualFileSystem files;
  files.mount(kEmbedded);
  files.mount(directory.path());

  const auto expected = (directory.path() / "models/cube.obj").lexically_normal();
  EXPECT_EQ(files.disk_path("models/cube.obj"), expected);
  EXPECT_EQ(files.disk_path("assets/models/cube.obj"), expected);
  EXPECT_EQ(files.disk_path(expected), expected);
  EXPECT_EQ(files.disk_path("missing.obj"), "missing.obj");
  EXPECT_EQ(files.disk_path("shaders/light.glsl"), "shaders/light.glsl");  // embedded: not on the disk
}

TEST(VirtualFileSystem, AbsolutePathsNeedNoMount) {
  const TemporaryDirectory directory;
  directory.write("file.txt", "content");
  const kEn::VirtualFileSystem files;
  EXPECT_EQ(read(files, directory.path() / "file.txt"), "content");
  EXPECT_FALSE(files.find(directory.path() / "missing.txt").has_value());
}

TEST(VirtualFileSystem, ReadsBinaryFilesUnchangedFromAnyDirectory) {
  // Polish letters are part of the code page of some systems, Japanese ones of others: at least one is foreign
  const TemporaryDirectory directory;
  const auto path = kEn::util::path_from_utf8("za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 \xE6\x97\xA5\xE6\x9C\xAC/a.bin");
  const std::string content("a\r\nb\0c\n", 7);
  directory.write(path, content);

  kEn::VirtualFileSystem files;
  files.mount(directory.path());
  EXPECT_EQ(read(files, path), content);
  EXPECT_EQ(kEn::util::path_from_utf8(kEn::util::path_to_utf8(path)), path);
}

TEST(VirtualFileSystem, AssetsOfTheWorkingDirectoryAreTheLastResort) {
  const TemporaryDirectory directory;
  directory.write("assets/only_in_working_directory.txt", "x");

  kEn::VirtualFileSystem files;
  {
    const WorkingDirectory working_directory(directory.path());
    files.mount_application_assets();
  }
  EXPECT_EQ(read(files, "only_in_working_directory.txt"), "x");  // also after the working directory has changed
}

TEST(Executable, DirectoryDoesNotDependOnTheWorkingDirectory) {
  const TemporaryDirectory directory;
  const auto before = kEn::executable_directory();
  const WorkingDirectory working_directory(directory.path());
  EXPECT_EQ(kEn::executable_directory(), before);
  EXPECT_TRUE(before.is_absolute());
  EXPECT_NE(before, std::filesystem::current_path());
}

}  // namespace
