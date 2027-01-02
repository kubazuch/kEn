#pragma once

// The parameters of phong.hpp, used as
//   layout(std140) uniform Material { material u_Material; };
struct material {
  float ka;
  float kd;
  float ks;
  float m;

  vec3 surface_color;

  bool emissive;

  bool has_diffuse_map;
  bool has_height_map;
  bool has_normal_map;
  bool has_specular_map;
};
