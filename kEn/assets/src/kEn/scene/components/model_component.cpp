#include "model_component.hpp"

#include <memory>

#include <kEn/core/assert.hpp>
#include <kEn/renderer/renderer.hpp>
#include <kEn/renderer/scene_renderer.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/scene/component.hpp>

namespace kEn {

void ModelComponent::submit(SceneRenderer& renderer, Shader& shader, double /*alpha*/) {
  KEN_CORE_ASSERT(has_parent(), "Can't render parentless model!");
  model_->submit(renderer, shader, transform());
}

void ModelComponent::render(Shader& shader, double /*alpha*/) {
  KEN_CORE_ASSERT(has_parent(), "Can't render parentless model!");
  model_->submit(Renderer::default_instance(), shader, transform());
}

std::unique_ptr<GameComponent> ModelComponent::clone() const { return std::make_unique<ModelComponent>(model_); }

}  // namespace kEn
