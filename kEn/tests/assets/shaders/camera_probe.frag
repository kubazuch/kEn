#version 450 core

#include "camera"

layout(location = 0) out vec4 o_Color;

// The same values as scene_probe in scene_renderer_test.cpp, and one from each matrix
void main() { o_Color = vec4(u_Ambient.r, u_CameraPos.x, u_V[3].x + 10.0 * u_P[3].x, u_VP[3].x); }
