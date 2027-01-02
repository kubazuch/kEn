#pragma once

#include <mEn/vec3.hpp>

#include <kEn/renderer/material.hpp>

/** @file
 *  @ingroup ken
 *  @brief The material that light.glsl shades and that models are loaded with.
 */

namespace kEn::phong {

inline constexpr MaterialParam<float> kAmbient{.name = "u_Material.ka", .value = 0.5F, .label = "ambient"};
inline constexpr MaterialParam<float> kDiffuse{.name = "u_Material.kd", .value = 0.5F, .label = "diffuse"};
inline constexpr MaterialParam<float> kSpecular{.name = "u_Material.ks", .value = 0.5F, .label = "specular"};
inline constexpr MaterialParam<float> kShininess{
    .name = "u_Material.m", .value = 50.F, .label = "shininess", .min = 1.F, .max = 100.F};

/** @brief Colour of a surface without a diffuse map. */
inline constexpr MaterialParam<mEn::Vec3> kSurfaceColor{
    .name = "u_Material.surface_color", .value = mEn::Vec3(1.F), .label = "surface color"};

inline constexpr MaterialParam<bool> kEmissive{.name = "u_Material.emissive", .value = false, .label = "emissive"};

inline constexpr MaterialTexture kDiffuseMap{
    .sampler = "u_DiffuseMap", .present = "u_Material.has_diffuse_map", .label = "diffuse"};
inline constexpr MaterialTexture kHeightMap{
    .sampler = "u_HeightMap", .present = "u_Material.has_height_map", .label = "height"};
inline constexpr MaterialTexture kNormalMap{
    .sampler = "u_NormalMap", .present = "u_Material.has_normal_map", .label = "normal"};
inline constexpr MaterialTexture kSpecularMap{
    .sampler = "u_SpecularMap", .present = "u_Material.has_specular_map", .label = "specular"};

[[nodiscard]] Material material();

}  // namespace kEn::phong
