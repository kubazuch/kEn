#version 450 core

#include "camera"

layout(location = 0) in vec3 a_Position;

uniform mat4 u_M;

void main() { gl_Position = u_VP * u_M * vec4(a_Position, 1.0); }
