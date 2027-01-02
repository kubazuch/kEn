#include "phong.hpp"

#include <kEn/renderer/material.hpp>

namespace kEn::phong {

Material material() {
  Material material;
  const auto set_default = [&material](const auto& param) { material.set(param, param.value); };
  set_default(kAmbient);
  set_default(kDiffuse);
  set_default(kSpecular);
  set_default(kShininess);
  set_default(kSurfaceColor);
  set_default(kEmissive);
  return material;
}

}  // namespace kEn::phong
