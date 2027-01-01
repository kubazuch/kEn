#version 450 core

layout(location = 0) in vec2 a_Corner;

out vec3 v_Pos;
out flat int v_Plane;  // the axis perpendicular to the grid: 0 = X, 1 = Y, 2 = Z
out flat float v_Radius;

uniform mat4 u_V;
uniform mat4 u_P;
uniform mat4 u_VP;
uniform vec3 u_CameraPos;
uniform float u_Radius;

void main() {
  vec3 towards_camera = vec3(u_V[0][2], u_V[1][2], u_V[2][2]);

  v_Plane  = 1;
  v_Radius = u_Radius;
  if (u_P[3][3] == 1.0) {  // orthographic
    // The floor would be a line when seen exactly from the side
    const float kAligned = 1.0 - 1e-5;
    if (abs(towards_camera.z) > kAligned) {
      v_Plane = 2;
    } else if (abs(towards_camera.x) > kAligned) {
      v_Plane = 0;
    }
    v_Radius = max(u_Radius, 3.0 * max(1.0 / u_P[0][0], 1.0 / u_P[1][1]));
  } else {
    towards_camera = u_CameraPos;
  }

  // Counter-clockwise as seen from the camera, so that back faces may be culled
  vec2 corner = towards_camera[v_Plane] < 0.0 ? a_Corner.yx : a_Corner;
  vec3 offset = v_Plane == 0 ? vec3(0.0, corner) : v_Plane == 1 ? vec3(corner.y, 0.0, corner.x) : vec3(corner, 0.0);

  v_Pos          = u_CameraPos + offset * v_Radius;
  v_Pos[v_Plane] = 0.0;
  gl_Position    = u_VP * vec4(v_Pos, 1.0);
}
