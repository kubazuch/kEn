#pragma once

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <system_error>

#include <kEn/core/core.hpp>

/** @brief A new directory that is deleted with its files at the end of the scope. */
class TemporaryDirectory {
 public:
  TemporaryDirectory() {
    static std::atomic<int> counter = 0;
    // Tests run in parallel processes
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ =
        std::filesystem::temp_directory_path() / ("kEn_test_" + std::to_string(now) + "_" + std::to_string(counter++));
    std::filesystem::create_directories(path_);
  }

  ~TemporaryDirectory() {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
  }

  DELETE_COPY_MOVE(TemporaryDirectory);

  [[nodiscard]] const std::filesystem::path& path() const { return path_; }

  /** @brief Creates a file with its parent directories. */
  void write(const std::filesystem::path& relative, std::string_view content) const {
    std::filesystem::create_directories((path_ / relative).parent_path());
    std::ofstream file(path_ / relative, std::ios::binary);
    file << content;
    ASSERT_TRUE(file.good()) << relative;
  }

 private:
  std::filesystem::path path_;
};
