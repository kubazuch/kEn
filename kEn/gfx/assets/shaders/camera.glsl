#pragma once

// Set by SceneRenderer
layout(std140, binding = 12) uniform Camera {
  mat4 u_V;
  mat4 u_P;
  mat4 u_VP;
  vec3 u_CameraPos;
  vec3 u_Ambient;
};
