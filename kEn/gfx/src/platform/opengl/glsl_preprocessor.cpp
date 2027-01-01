#include "glsl_preprocessor.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <kEn/core/log.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/util/utf8_path.hpp>
#include <kEn/util/virtual_file_system.hpp>

namespace kEn {

namespace {

/** @brief Name for messages: relative to the shader directory where possible. */
std::string display_name(const VirtualFile& file) {
  std::filesystem::path name           = file.path();
  const std::filesystem::path relative = name.lexically_relative(Shader::kShaderDirectory);
  if (!relative.empty() && *relative.begin() != "..") {
    name = relative;
  }
  return (file.is_embedded() ? "<kEn>/" : "") + util::path_to_utf8(name);
}

class Preprocessor {
 public:
  explicit Preprocessor(const VirtualFileSystem& files) : files_(&files) {}

  PreprocessedGlsl run(const VirtualFile& root) {
    std::string source = expand(source_id(root));
    return {.source = std::move(source), .file_names = std::move(names_)};
  }

 private:
  struct Source {
    VirtualFile file;
    bool in_progress = false;
    bool once        = false;
  };

  /** @brief Returns the number of the file, which is its index in sources_ and names_. */
  std::size_t source_id(const VirtualFile& file) {
    const auto it = std::ranges::find(sources_, file, &Source::file);
    if (it != sources_.end()) {
      return static_cast<std::size_t>(it - sources_.begin());
    }
    sources_.push_back({.file = file});
    names_.push_back(display_name(file));
    return sources_.size() - 1;
  }

  [[nodiscard]] std::optional<VirtualFile> find_include(const std::filesystem::path& name,
                                                        const VirtualFile& including) const {
    for (const auto& directory : {including.path().parent_path(), std::filesystem::path(Shader::kShaderDirectory)}) {
      for (const char* extension : {"", ".glsl"}) {
        std::filesystem::path path = (directory / name).lexically_normal();
        path += extension;
        const auto file = path == including.path() ? files_->find_overridden(including) : files_->find(path);
        if (file) {
          return file;
        }
      }
    }
    return std::nullopt;
  }

  std::string expand(std::size_t id) {
    if (sources_[id].in_progress) {
      KEN_CORE_WARN("Circular shader include of {}", names_[id]);
      return "";
    }
    if (sources_[id].once) {
      return "";
    }

    const VirtualFile file = sources_[id].file;  // a copy: includes add to sources_
    const auto content     = file.read();
    if (!content) {
      KEN_CORE_ERROR("Cannot read shader file {}", names_[id]);
      return "";
    }

    static const std::regex kInclude(R"(^\s*#\s*include\s+\"(.+)\"\s*$)");
    static const std::regex kPragmaOnce(R"(^\s*#\s*pragma\s+once\s*$)");

    sources_[id].in_progress = true;
    std::istringstream input(*content);
    std::ostringstream output;
    std::string line;
    // Lines that are removed stay empty, so that the following ones keep their numbers
    for (std::size_t number = 1; std::getline(input, line); ++number) {
      if (line.ends_with('\r')) {
        line.pop_back();
      }

      std::smatch match;
      if (id != 0 && line.starts_with("#version")) {
        KEN_CORE_WARN("Ignoring #version in included file {}", names_[id]);
        output << '\n';
      } else if (std::regex_match(line, kPragmaOnce)) {
        sources_[id].once = true;
        output << '\n';
      } else if (std::regex_match(line, match, kInclude)) {
        const auto included = find_include(util::path_from_utf8(match[1].str()), file);
        if (!included) {
          KEN_CORE_ERROR("{}:{}: cannot find include \"{}\"", names_[id], number, match[1].str());
          output << '\n';
          continue;
        }
        const std::size_t included_id = source_id(*included);
        output << "#line 1 " << included_id << '\n' << expand(included_id) << '\n';
        output << "#line " << number + 1 << ' ' << id << '\n';
      } else {
        output << line << '\n';
      }
    }
    sources_[id].in_progress = false;
    return output.str();
  }

  const VirtualFileSystem* files_;
  std::vector<Source> sources_;
  std::vector<std::string> names_;
};

}  // namespace

PreprocessedGlsl preprocess_glsl(const VirtualFileSystem& files, const VirtualFile& root) {
  return Preprocessor(files).run(root);
}

}  // namespace kEn
