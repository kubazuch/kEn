#pragma once

#include <glad/gl.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <mEn.hpp>
#include <mEn/features/type_ptr.hpp>

#include <kEn/core/core.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/util/string_hash.hpp>
#include <kEn/util/virtual_file_system.hpp>

namespace kEn {

/**
 * @brief Upload a single uniform value to an OpenGL program at a known location.
 *
 * @tparam T Supported types: bool, int, uint32_t, float, mEn::Vec2/3/4, mEn::Mat3/4.
 * @param program  OpenGL program object.
 * @param location Uniform location (as returned by glGetUniformLocation).
 * @param value    Value to upload.
 *
 * @note Uses glProgramUniform* (Direct State Access) calls.
 * @warning Passing an invalid location (e.g. -1) is a no-op for most drivers but
 *          you should avoid it when possible.
 */
template <typename T>
inline void set_uniform(GLuint program, GLint location, const T& value) {
  if constexpr (std::is_same_v<T, bool>) {
    glProgramUniform1i(program, location, value ? 1 : 0);
  } else if constexpr (std::is_same_v<T, int>) {
    glProgramUniform1i(program, location, value);
  } else if constexpr (std::is_same_v<T, uint32_t>) {
    glProgramUniform1ui(program, location, value);
  } else if constexpr (std::is_same_v<T, float>) {
    glProgramUniform1f(program, location, value);
  } else if constexpr (std::is_same_v<T, mEn::Vec2>) {
    glProgramUniform2f(program, location, value.x, value.y);
  } else if constexpr (std::is_same_v<T, mEn::Vec3>) {
    glProgramUniform3f(program, location, value.x, value.y, value.z);
  } else if constexpr (std::is_same_v<T, mEn::Vec4>) {
    glProgramUniform4f(program, location, value.x, value.y, value.z, value.w);
  } else if constexpr (std::is_same_v<T, mEn::Mat3>) {
    glProgramUniformMatrix3fv(program, location, 1, GL_FALSE, mEn::value_ptr(value));
  } else if constexpr (std::is_same_v<T, mEn::Mat4>) {
    glProgramUniformMatrix4fv(program, location, 1, GL_FALSE, mEn::value_ptr(value));
  } else {
    static_assert(always_false_v<T>, "Unsupported uniform type");
  }
}

/**
 * @brief Upload a 1D scalar uniform array to an OpenGL program at a known location.
 *
 * @tparam T Supported element types: int, uint32_t, float.
 * @param program  OpenGL program object.
 * @param location Uniform location (as returned by glGetUniformLocation).
 * @param values   Elements to upload.
 *
 * @note Uses glProgramUniform1*v (Direct State Access) calls.
 */
template <typename T>
inline void set_uniform_array(GLuint program, GLint location, std::span<const T> values) {
  using U = std::remove_cv_t<T>;
  if constexpr (std::is_same_v<U, int>) {
    glProgramUniform1iv(program, location, static_cast<GLsizei>(values.size()), values.data());
  } else if constexpr (std::is_same_v<U, uint32_t>) {
    glProgramUniform1uiv(program, location, static_cast<GLsizei>(values.size()), values.data());
  } else if constexpr (std::is_same_v<U, float>) {
    glProgramUniform1fv(program, location, static_cast<GLsizei>(values.size()), values.data());
  } else {
    static_assert(always_false_v<T>, "Unsupported uniform array type");
  }
}

/**
 * @brief OpenGL implementation of Shader.
 *
 * Supports:
 * - Vertex/fragment programs created from in-memory sources
 * - File-based loading with optional geometry/tessellation stages
 * - Preprocessing, see preprocess_glsl()
 * - Uniform location caching and uniform-block binding helpers
 *
 * @note This class is not thread-safe: it mutates internal caches in const methods.
 */
class OpenglShader final : public Shader {
 public:
  /**
   * @brief Construct and compile/link from provided vertex/fragment sources.
   *
   * @param name         Debug/display name for logs.
   * @param vertex_src   Vertex shader GLSL source.
   * @param fragment_src Fragment shader GLSL source.
   *
   * @warning Compilation/link errors may trigger engine assertions.
   */
  OpenglShader(std::string_view name, std::string_view vertex_src, std::string_view fragment_src);

  /**
   * @brief Construct and compile/link by loading sources from files.
   *
   * Loads @p path with the extensions @c .vert and @c .frag, and @c .geom, @c .tesc and @c .tese for the stages set in
   * @p config. The files are preprocessed, see preprocess_glsl().
   *
   * @param files  Where the sources and their includes are looked up.
   * @param path   Path without extension, relative to Shader::kShaderDirectory.
   * @param config Optional stages/features to enable.
   *
   * @throws std::runtime_error if a file does not exist or a stage does not compile.
   * @warning Compilation/link errors may trigger engine assertions.
   */
  OpenglShader(const VirtualFileSystem& files, const std::filesystem::path& path, ShaderConfig config);

  /** @brief Tag type selecting the compute-program constructor overload. */
  struct ComputeTag {};

  /** @brief Construct and link a compute-only program from the file @p path with the extension @c .comp. */
  OpenglShader(const VirtualFileSystem& files, const std::filesystem::path& path, ComputeTag tag);

  ~OpenglShader() override;

  [[nodiscard]] std::uintptr_t native_handle() const noexcept override {
    return static_cast<std::uintptr_t>(renderer_id_);
  }

  // <Uniforms>

  [[nodiscard]] UniformLocation find_uniform(std::string_view name) const override {
    return static_cast<UniformLocation>(cached_location(name).location);
  }

  void set_uniform_any(UniformLocation location, const UniformValue& value) const override {
    if (location != UniformLocation::None) {
      std::visit([&](const auto& x) { kEn::set_uniform(renderer_id_, static_cast<GLint>(location), x); }, value);
    }
  }

  [[nodiscard]] std::optional<std::uint32_t> texture_slot(std::string_view sampler) const override;
  [[nodiscard]] std::optional<UniformBlockLayout> uniform_block(std::string_view block_name) const override;

  void set_uniform_any(std::string_view name, const UniformValue& value) const override {
    std::visit(
        [&](auto const& x) {
          const GLint location = uniform_location(name);
          kEn::set_uniform(renderer_id_, location, x);
        },
        value);
  }

  void set_uniform_array_any(std::string_view name, const UniformArray& values) const override {
    std::visit(
        [&](auto span) {
          const GLint location = uniform_location(name);
          kEn::set_uniform_array(renderer_id_, location, span);
        },
        values);
  }

  void bind_uniform_block(std::string_view block_name, ShaderStage stage, std::uint32_t binding) const override;
  [[nodiscard]] std::optional<std::uint32_t> uniform_block_binding(std::string_view block_name,
                                                                   ShaderStage stage) const override;

  // </Uniforms>

  std::string_view name() const override { return name_; }

  DELETE_COPY_MOVE(OpenglShader);

 private:
  struct StageFile {
    GLenum type;
    std::string_view extension;
  };

  /** @brief Compiles the files of all @p stages and links them. */
  void load_program(const VirtualFileSystem& files, const std::filesystem::path& path,
                    std::span<const StageFile> stages);

  /**
   * @brief Compile a single GLSL stage.
   *
   * @param src            GLSL source.
   * @param type           GL shader stage enum (e.g. GL_VERTEX_SHADER).
   * @param debug_name     Name used in error messages/logs.
   * @param source_id_map  Optional mapping used to annotate compiler logs (#line ids).
   * @return Compiled shader object id, or 0 on failure.
   *
   * @warning On compilation failure, logs diagnostics and may assert.
   */
  static GLuint create_shader(std::string_view src, GLenum type, std::string_view debug_name,
                              std::vector<std::string>* source_id_map = nullptr);

  /**
   * @brief Create and link a program from vertex/fragment sources.
   *
   * @param vertex_src   Vertex stage GLSL source.
   * @param fragment_src Fragment stage GLSL source.
   */
  void create_program(std::string_view vertex_src, std::string_view fragment_src);

  /**
   * @brief Link (and in debug builds validate) the currently attached program.
   *
   * @warning On link/validation failure, logs diagnostics and asserts.
   */
  void link_shader() const;

  /**
   * @brief Get (and cache) the uniform location for a given name.
   *
   * @param name Uniform name as declared in the shader.
   * @return Location, or -1 if not found/active.
   *
   * @note Logs a warning the first time a uniform is not found.
   */
  GLint uniform_location(std::string_view name) const;

  struct CachedLocation {
    GLint location  = -1;
    bool was_logged = false;
  };

  CachedLocation& cached_location(std::string_view name) const;

  std::uint32_t renderer_id_;
  mutable std::unordered_map<std::string, CachedLocation, StringHash, std::equal_to<>> uniform_locations_;
  mutable std::unordered_map<GLuint, GLuint> uniform_block_bindings_;
  std::string name_;
};

}  // namespace kEn
