#version 450 core

#include "camera"

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;

out vec4 v_Color;

void main() {
  v_Color     = a_Color;
  gl_Position = u_VP * vec4(a_Position, 1.0);
}
