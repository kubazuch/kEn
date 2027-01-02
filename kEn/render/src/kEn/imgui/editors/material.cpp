#include "material.hpp"

#include <imgui/imgui.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <variant>

#include <mEn/features/type_ptr.hpp>
#include <mEn/fwd.hpp>

#include <kEn/renderer/material.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>

namespace kEn::ui {

namespace {

// Returns the new value if the user changed it
std::optional<UniformValue> edit(const kEn::Material::Parameter& parameter) {
  const char* label = parameter.label.c_str();
  return std::visit(
      [&]<class T>(T value) -> std::optional<UniformValue> {
        bool changed = false;  // NOLINT(misc-const-correctness): only matrices leave it alone
        if constexpr (std::is_same_v<T, bool>) {
          changed = ImGui::Checkbox(label, &value);
        } else if constexpr (std::is_same_v<T, int>) {
          changed = ImGui::SliderInt(label, &value, static_cast<int>(parameter.min), static_cast<int>(parameter.max));
        } else if constexpr (std::is_same_v<T, std::uint32_t>) {
          const auto min = static_cast<std::uint32_t>(parameter.min);
          const auto max = static_cast<std::uint32_t>(parameter.max);
          changed        = ImGui::SliderScalar(label, ImGuiDataType_U32, &value, &min, &max);
        } else if constexpr (std::is_same_v<T, float>) {
          changed = ImGui::SliderFloat(label, &value, parameter.min, parameter.max);
        } else if constexpr (std::is_same_v<T, mEn::Vec2>) {
          changed = ImGui::SliderFloat2(label, mEn::value_ptr(value), parameter.min, parameter.max);
        } else if constexpr (std::is_same_v<T, mEn::Vec3>) {
          changed = ImGui::ColorEdit3(label, mEn::value_ptr(value), ImGuiColorEditFlags_Float);
        } else if constexpr (std::is_same_v<T, mEn::Vec4>) {
          changed = ImGui::ColorEdit4(label, mEn::value_ptr(value), ImGuiColorEditFlags_Float);
        } else {
          ImGui::TextDisabled("%s: matrix", label);
        }
        return changed ? std::optional<UniformValue>(value) : std::nullopt;
      },
      parameter.value);
}

}  // namespace

void Material(kEn::Material& mat) {
  if (!mat.parameters().empty() && ImGui::TreeNode("Parameters")) {
    for (std::size_t i = 0; i < mat.parameters().size(); ++i) {
      ImGui::PushID(static_cast<int>(i));
      if (const auto value = edit(mat.parameters()[i])) {
        mat.set_value(i, *value);
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }

  if (!mat.textures().empty() && ImGui::TreeNode("Textures")) {
    for (const auto& slot : mat.textures()) {
      if (slot.texture == nullptr || !ImGui::TreeNode(slot.label.c_str())) {
        continue;
      }
      const kEn::Texture& texture = *slot.texture;
      const float width           = ImGui::GetContentRegionAvail().x;
      const float height          = width * static_cast<float>(texture.height()) / static_cast<float>(texture.width());
      ImGui::Text("%ux%u", texture.width(), texture.height());
      ImGui::Image(texture.imgui_id(), {width, height}, {0, 1}, {1, 0});
      ImGui::TreePop();
    }
    ImGui::TreePop();
  }
}

}  // namespace kEn::ui
