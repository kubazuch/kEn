#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <mEn.hpp>

#include <kEn/core/core.hpp>
#include <kEn/util/enum_set.hpp>

/** @file
 *  @ingroup ken
 */

namespace kEn {

class UniformBuffer;

/**
 * @brief Identifies a single programmable stage of the GPU pipeline.
 *
 * Passed to binding calls (e.g. @ref Shader::bind_uniform_block,
 * @ref RenderContext::bind_texture) as a hint for stage-aware backends (e.g. D3D11).
 * OpenGL implementations ignore this hint -- all resource bindings are global.
 */
enum class ShaderStage : std::uint8_t {
  Vertex,         /**< Vertex processing stage. */
  Fragment,       /**< Fragment (pixel) shading stage. */
  Geometry,       /**< Optional geometry stage; set in @ref ShaderConfig::stages. */
  TessControl,    /**< Tessellation control stage; set in @ref ShaderConfig::stages. */
  TessEvaluation, /**< Tessellation evaluation stage; set in @ref ShaderConfig::stages. */
  Compute,        /**< Compute stage; set in @ref ShaderConfig::stages. */
  Count,
};

/**
 * @brief C++20 convenience namespace: imports @ref ShaderStage enumerators without qualification.
 *
 * Include-and-use pattern: @code{.cpp}
 * using namespace kEn::shader_stage;
 * ctx.bind_texture(0, Fragment, *tex);
 * @endcode
 */
namespace shader_stage {

using enum ShaderStage;

}  // namespace shader_stage

/**
 * @brief Variant of supported uniform value types.
 *
 * Backends are expected to support setting uniforms for all contained types.
 */
using UniformValue = std::variant<bool, int, uint32_t, float, mEn::Vec2, mEn::Vec3, mEn::Vec4, mEn::Mat3, mEn::Mat4>;

/** @brief Types of uniforms, in the order of @ref UniformValue. */
enum class UniformType : std::uint8_t { Bool, Int, UInt, Float, Vec2, Vec3, Vec4, Mat3, Mat4, Other };

static_assert(std::variant_size_v<UniformValue> == static_cast<std::size_t>(UniformType::Other));

[[nodiscard]] constexpr UniformType uniform_type(const UniformValue& value) {
  return static_cast<UniformType>(value.index());
}

/** @brief Where a uniform is in one shader, see Shader::find_uniform(). */
// NOLINTNEXTLINE(performance-enum-size): holds any location, not only the named one
enum class UniformLocation : std::int32_t { None = -1 /**< The shader does not use the uniform. */ };

struct UniformBlockMember {
  std::string name; /**< "struct.member" for a member of a struct. */
  UniformType type{};
  std::size_t offset        = 0;
  std::size_t matrix_stride = 0; /**< Bytes between columns. */
};

struct UniformBlockLayout {
  std::size_t size = 0;
  std::vector<UniformBlockMember> members;
};

/**
 * @brief Variant of supported uniform array types.
 *
 * Arrays are intended for 1D scalar uniform arrays (e.g. int[], uint[], float[]).
 */
using UniformArray = std::variant<std::span<const int>, std::span<const uint32_t>, std::span<const float>>;

/**
 * @brief Optional shader stages to enable when loading from files.
 *
 * Vertex and Fragment stages are always loaded; only set optional stages here.
 * TessControl and TessEvaluation are loaded and linked independently, but both must
 * be set to enable tessellation.
 */
struct ShaderConfig {
  util::EnumSet<ShaderStage> stages;
};

/**
 * @brief Abstract GPU shader program interface.
 *
 * A Shader represents a linked GPU program. Implementations are responsible for
 * compiling, linking, binding, and updating uniforms/uniform blocks.
 */
class Shader {
 public:
  /**
   * @brief Virtual destructor.
   *
   * Allows deleting backend implementations via a Shader pointer.
   */
  virtual ~Shader() = default;
  DELETE_COPY_MOVE(Shader);

  /** @brief Never reused, unlike the address. */
  [[nodiscard]] std::uint64_t id() const noexcept { return id_; }

  /** @brief Return the platform-native GPU program handle. */
  [[nodiscard]] virtual std::uintptr_t native_handle() const noexcept = 0;

  // <Uniforms>

  /** @brief Returns a location for this shader only; None if the uniform is unused or in a uniform block. */
  [[nodiscard]] virtual UniformLocation find_uniform(std::string_view name) const = 0;

  /** @brief Sets a uniform by location; does nothing for UniformLocation::None. */
  virtual void set_uniform_any(UniformLocation location, const UniformValue& value) const = 0;

  /** @brief Returns the slot for RenderContext::bind_texture(), if the shader uses the sampler. */
  [[nodiscard]] virtual std::optional<std::uint32_t> texture_slot(std::string_view sampler) const = 0;

  /** @brief Returns the layout of a block, if the shader uses it. Slow: asks the driver for every member. */
  [[nodiscard]] virtual std::optional<UniformBlockLayout> uniform_block(std::string_view block_name) const = 0;

  /**
   * @brief Set a uniform by name using a type-erased value.
   *
   * @param name  Uniform name as declared in the shader.
   * @param value Value to upload; must be one of UniformValue's alternatives.
   *
   * @note Backends may log a warning if the uniform is not found/active.
   * @note Not guaranteed to be thread-safe; intended for the render thread.
   */
  virtual void set_uniform_any(std::string_view name, const UniformValue& value) const = 0;

  /**
   * @brief Set a 1D scalar uniform array by name using a type-erased span.
   *
   * @param name   Uniform name as declared in the shader.
   * @param values Scalar values to upload; must be one of UniformArray's alternatives.
   *
   * @note Backends may log a warning if the uniform is not found/active.
   */
  virtual void set_uniform_array_any(std::string_view name, const UniformArray& values) const = 0;

  /**
   * @brief Convenience typed wrapper around set_uniform_any().
   *
   * @tparam T One of the types supported by UniformValue.
   * @param name  Uniform name as declared in the shader.
   * @param value Value to upload.
   */
  template <class T>
  void set_uniform(std::string_view name, const T& value) const {
    set_uniform_any(name, UniformValue{value});
  }

  template <class T>
  void set_uniform(UniformLocation location, const T& value) const {
    set_uniform_any(location, UniformValue{value});
  }

  /**
   * @brief Convenience typed wrapper around set_uniform_array_any().
   *
   * @tparam T One of the scalar element types supported by UniformArray.
   * @param name   Uniform name as declared in the shader.
   * @param values Scalar values to upload.
   */
  template <class T>
  void set_uniform_array(std::string_view name, std::span<T> values) const {
    set_uniform_array_any(name, UniformArray{values});
  }

  /**
   * @brief Bind a named uniform block to a binding point.
   *
   * Associates the shader's uniform block with a binding index.  An actual
   * UniformBuffer must also be bound to the same point for data to be visible.
   *
   * @param block_name  Uniform block name as declared in the shader.
   * @param stage       Shader stage hint used by the backend to select the correct binding point.
   * @param binding     Binding point index to use.
   */
  virtual void bind_uniform_block(std::string_view block_name, ShaderStage stage, std::uint32_t binding) const = 0;

  /**
   * @brief Query the binding point currently assigned to a named uniform block.
   *
   * @param block_name  Uniform block name as declared in the shader.
   * @param stage       Shader stage hint used by the backend to select the correct binding point.
   * @return The binding point, or @c std::nullopt if the block does not exist or
   *         has not been bound yet.
   */
  [[nodiscard]] virtual std::optional<std::uint32_t> uniform_block_binding(std::string_view block_name,
                                                                           ShaderStage stage) const = 0;

  // </Uniforms>

  /**
   * @brief Get the human-readable name of this shader.
   *
   * Typically used for logging/debug UI.
   */
  virtual std::string_view name() const = 0;

  /** @brief Directory of the shaders inside Device::files(); the paths given to Device::create_shader() start there. */
  static constexpr std::string_view kShaderDirectory = "shaders";

  /** @brief Directory of the shaders relative to the working directory. */
  KEN_DEPRECATED("use Device::files() with kShaderDirectory")
  static constexpr std::string_view kShaderPath = "assets/shaders";

 protected:
  Shader();

 private:
  std::uint64_t id_;
};

}  // namespace kEn
