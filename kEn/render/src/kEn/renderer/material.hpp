#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <kEn/renderer/shader.hpp>

/** @file
 *  @ingroup ken
 *  @brief Surface descriptions with any parameters and textures a shader needs.
 */

namespace kEn {

struct MutableBuffer;
struct UniformBuffer;
class RenderContext;
class Texture;

/** @brief Names a parameter of a @ref Material. */
template <class T>
  requires std::constructible_from<UniformValue, std::in_place_type_t<T>, const T&>
struct MaterialParam {
  std::string_view name; /**< "struct.member" for a member of a struct. */
  T value{};             /**< Returned by Material::get() while not set. */
  std::string_view label;
  float min = 0.F; /**< Range in the editor only. */
  float max = 1.F;
};

/** @brief Names a texture of a @ref Material. */
struct MaterialTexture {
  std::string_view sampler; /**< Needs its own `layout(binding = n)` in the shader. */
  std::string_view present; /**< Optional bool parameter, true if there is a texture. */
  std::string_view label;
};

/**
 * @brief Parameters and textures for the block "Material" and the samplers of a shader; see phong.hpp for an example.
 *
 * A shader ignores what it does not declare, and reads zero for what is not set. Values are uploaded only after a
 * change, so share one material between objects that look the same. Release it before the device.
 */
class Material {
 public:
  static constexpr std::uint32_t kBinding      = 13;  // reserved
  static constexpr std::string_view kBlockName = "Material";

  struct Parameter {
    std::string name;
    std::string label;
    UniformValue value;
    float min;
    float max;
  };

  struct TextureSlot {
    std::string sampler;
    std::string present;
    std::string label;
    std::shared_ptr<Texture> texture; /**< Null after the texture was removed. */
  };

  template <class T>
  void set(const MaterialParam<T>& param, const std::type_identity_t<T>& value) {
    set_parameter({.name  = std::string(param.name),
                   .label = std::string(param.label.empty() ? param.name : param.label),
                   .value = value,
                   .min   = param.min,
                   .max   = param.max});
  }

  template <class T>
  [[nodiscard]] T get(const MaterialParam<T>& param) const {
    const Parameter* parameter = find_parameter(param.name);
    const T* value             = parameter != nullptr ? std::get_if<T>(&parameter->value) : nullptr;
    return value != nullptr ? *value : param.value;
  }

  /** @brief Sets a texture, or removes it if @p texture is null. */
  void set(const MaterialTexture& slot, std::shared_ptr<Texture> texture);

  [[nodiscard]] std::shared_ptr<Texture> get(const MaterialTexture& slot) const;

  [[nodiscard]] std::span<const Parameter> parameters() const { return parameters_; }

  [[nodiscard]] std::span<const TextureSlot> textures() const { return textures_; }

  /** @brief Changes a value of @ref parameters(); the type must stay the same. */
  void set_value(std::size_t index, const UniformValue& value);

  /** @brief Uploads the parameters if they changed, and binds everything for draws with @p shader. */
  void apply(const Shader& shader, RenderContext& context) const;

  bool transparent = false; /**< Draw after the opaque objects. */

 private:
  /** @brief Reflection of one shader, and the buffer in the layout of its block. */
  struct ShaderBinding {
    struct Member {
      std::size_t source;  // index of the parameter or texture
      bool is_present_flag;
      std::size_t offset;
      std::size_t matrix_stride;
    };
    struct Sampler {
      std::size_t source;
      std::uint32_t slot;
    };

    std::uint64_t shader;
    std::uint64_t version;  // of the values in the buffer
    std::vector<std::byte> bytes;
    std::vector<Member> members;
    std::vector<Sampler> samplers;
    std::shared_ptr<MutableBuffer> data;
    std::shared_ptr<UniformBuffer> buffer;  // null if the shader has no block
  };

  /** @brief Bindings of one material; not copied with it. */
  struct ShaderBindings {
    ShaderBindings()  = default;
    ~ShaderBindings() = default;
    ShaderBindings(const ShaderBindings& /*other*/) {}
    ShaderBindings& operator=(const ShaderBindings& other) {
      if (this != &other) {
        items.clear();
      }
      return *this;
    }
    ShaderBindings(ShaderBindings&&) noexcept            = default;
    ShaderBindings& operator=(ShaderBindings&&) noexcept = default;

    std::vector<ShaderBinding> items;
  };

  void set_parameter(Parameter parameter);
  [[nodiscard]] const Parameter* find_parameter(std::string_view name) const;

  [[nodiscard]] ShaderBinding& binding_for(const Shader& shader, RenderContext& context) const;
  [[nodiscard]] ShaderBinding create_binding(const Shader& shader, RenderContext& context) const;
  void upload(ShaderBinding& binding) const;

  std::vector<Parameter> parameters_;
  std::vector<TextureSlot> textures_;
  std::uint64_t version_ = 1;  // increased by every change of a value
  mutable ShaderBindings bindings_;
};

}  // namespace kEn
