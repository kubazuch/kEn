#include "material.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <mEn/fwd.hpp>

#include <kEn/core/assert.hpp>
#include <kEn/core/log.hpp>
#include <kEn/renderer/buffer.hpp>
#include <kEn/renderer/device.hpp>
#include <kEn/renderer/render_context.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>

namespace kEn {

namespace {

// The oldest entry goes, so those of destroyed shaders do not pile up
constexpr std::size_t kMaxBindings = 16;

/** @brief Writes a value the way GLSL stores it in a uniform block. */
void write(std::span<std::byte> block, std::size_t offset, std::size_t matrix_stride, const UniformValue& value) {
  const auto copy = [block](std::size_t at, const auto& source) {
    std::memcpy(block.subspan(at, sizeof(source)).data(), &source, sizeof(source));
  };
  std::visit(
      [&]<class T>(const T& x) {
        if constexpr (std::is_same_v<T, bool>) {
          copy(offset, std::uint32_t{x});
        } else if constexpr (std::is_same_v<T, mEn::Mat3>) {
          for (std::size_t column = 0; column < 3; ++column) {
            copy(offset + (column * matrix_stride), x[column]);
          }
        } else if constexpr (std::is_same_v<T, mEn::Mat4>) {
          for (std::size_t column = 0; column < 4; ++column) {
            copy(offset + (column * matrix_stride), x[column]);
          }
        } else {
          copy(offset, x);
        }
      },
      value);
}

/** @brief Logs an error if the shader has @p name as a plain uniform, which a material does not set. */
void check_not_plain(const Shader& shader, std::string_view name) {
  if (shader.find_uniform(name) != UniformLocation::None) {
    KEN_CORE_ERROR("'{}' of shader '{}' gets no value from materials: declare it in the uniform block '{}'", name,
                   shader.name(), Material::kBlockName);
  }
}

}  // namespace

void Material::set(const MaterialTexture& slot, std::shared_ptr<Texture> texture) {
  ++version_;  // of the flag
  const auto it = std::ranges::find(textures_, slot.sampler, &TextureSlot::sampler);
  if (it != textures_.end()) {
    it->texture = std::move(texture);
    return;
  }
  textures_.push_back({.sampler = std::string(slot.sampler),
                       .present = std::string(slot.present),
                       .label   = std::string(slot.label.empty() ? slot.sampler : slot.label),
                       .texture = std::move(texture)});
  bindings_.items.clear();
}

std::shared_ptr<Texture> Material::get(const MaterialTexture& slot) const {
  const auto it = std::ranges::find(textures_, slot.sampler, &TextureSlot::sampler);
  return it != textures_.end() ? it->texture : nullptr;
}

void Material::set_parameter(Parameter parameter) {
  ++version_;
  const auto it = std::ranges::find(parameters_, parameter.name, &Parameter::name);
  if (it != parameters_.end() && it->value.index() == parameter.value.index()) {
    it->value = parameter.value;
    return;
  }
  if (it != parameters_.end()) {
    *it = std::move(parameter);
  } else {
    parameters_.push_back(std::move(parameter));
  }
  bindings_.items.clear();
}

const Material::Parameter* Material::find_parameter(std::string_view name) const {
  const auto it = std::ranges::find(parameters_, name, &Parameter::name);
  return it != parameters_.end() ? &*it : nullptr;
}

void Material::set_value(std::size_t index, const UniformValue& value) {
  Parameter& parameter = parameters_.at(index);
  KEN_CORE_ASSERT(parameter.value.index() == value.index(), "A parameter keeps its type");
  parameter.value = value;
  ++version_;
}

void Material::apply(const Shader& shader, RenderContext& context) const {
  ShaderBinding& binding = binding_for(shader, context);
  if (binding.buffer) {
    if (binding.version != version_) {
      upload(binding);
    }
    context.bind_uniform_buffer(kBinding, ShaderStage::Fragment, *binding.buffer);
  }
  for (const auto& [source, slot] : binding.samplers) {
    if (const auto& texture = textures_[source].texture) {
      context.bind_texture(slot, ShaderStage::Fragment, *texture);
    }
  }
}

Material::ShaderBinding& Material::binding_for(const Shader& shader, RenderContext& context) const {
  auto& items = bindings_.items;
  if (const auto it = std::ranges::find(items, shader.id(), &ShaderBinding::shader); it != items.end()) {
    return *it;
  }
  if (items.size() == kMaxBindings) {
    items.erase(items.begin());
  }
  items.push_back(create_binding(shader, context));
  return items.back();
}

Material::ShaderBinding Material::create_binding(const Shader& shader, RenderContext& context) const {
  ShaderBinding binding{};
  binding.shader = shader.id();

  const auto layout = shader.uniform_block(kBlockName);
  const auto add    = [&](std::string_view name, std::size_t source, const UniformValue* value) {
    if (name.empty()) {
      return;
    }
    if (layout) {
      const auto it = std::ranges::find(layout->members, name, &UniformBlockMember::name);
      if (it != layout->members.end()) {
        if (it->type == (value != nullptr ? uniform_type(*value) : UniformType::Bool)) {
          binding.members.push_back({.source          = source,
                                     .is_present_flag = value == nullptr,
                                     .offset          = it->offset,
                                     .matrix_stride   = it->matrix_stride});
        } else {
          KEN_CORE_ERROR("'{}' has another type in shader '{}' than in the material", name, shader.name());
        }
        return;
      }
    }
    check_not_plain(shader, name);
  };

  for (std::size_t i = 0; i < parameters_.size(); ++i) {
    add(parameters_[i].name, i, &parameters_[i].value);
  }
  for (std::size_t i = 0; i < textures_.size(); ++i) {
    add(textures_[i].present, i, nullptr);
    const auto slot = shader.texture_slot(textures_[i].sampler);
    if (!slot) {
      continue;
    }
    if (std::ranges::contains(binding.samplers, *slot, &ShaderBinding::Sampler::slot)) {
      KEN_CORE_ERROR("Two textures of a material use slot {} of shader '{}': give each sampler its own binding", *slot,
                     shader.name());
    }
    binding.samplers.push_back({.source = i, .slot = *slot});
  }

  if (layout) {
    shader.bind_uniform_block(kBlockName, ShaderStage::Fragment, kBinding);
    Device& device = context.device();
    binding.bytes.resize(layout->size);
    binding.data = device.create_mutable_buffer(
        {.size = layout->size, .usage = BufferUsage::Dynamic, .bind_flags = BufferBind::Uniform});
    binding.buffer = device.create_uniform_buffer(binding.data->underlying_buffer());
  }
  return binding;
}

void Material::upload(ShaderBinding& binding) const {
  for (const auto& [source, is_present_flag, offset, matrix_stride] : binding.members) {
    if (is_present_flag) {
      write(binding.bytes, offset, matrix_stride, textures_[source].texture != nullptr);
    } else {
      write(binding.bytes, offset, matrix_stride, parameters_[source].value);
    }
  }
  binding.data->set_data(binding.bytes.data(), binding.bytes.size());
  binding.version = version_;
}

}  // namespace kEn
