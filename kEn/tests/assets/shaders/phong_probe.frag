#version 450 core

#include "material"

layout(location = 0) out vec4 o_Color;

layout(std140) uniform Material { material u_Material; };

// Negative shininess: only the height map is present
void main() {
  bool only_height = u_Material.has_height_map && !u_Material.has_diffuse_map && !u_Material.has_normal_map &&
                     !u_Material.has_specular_map && !u_Material.emissive && u_Material.surface_color == vec3(1.0);
  o_Color = vec4(u_Material.ka, u_Material.kd, u_Material.ks, only_height ? -u_Material.m : u_Material.m);
}
