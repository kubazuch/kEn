#version 450 core

in vec3 v_Pos;
in flat int v_Plane;
in flat float v_Radius;

layout(location = 0) out vec4 o_Color;

uniform vec3 u_CameraPos;
uniform float u_CellSize;
uniform float u_MinCellPixels;
uniform vec4 u_MajorColor;
uniform vec4 u_MinorColor;
uniform vec4 u_AxisColors[3];

const float kLineWidth = 4.0;  // pixels, from one transparent edge to the other

// How much of the pixel a line at every multiple of spacing covers, for the lines across each coordinate
vec2 coverage(vec2 from_line, vec2 pixel) {
  return 1.0 - abs(clamp(from_line / (pixel * kLineWidth), 0.0, 1.0) * 2.0 - 1.0);
}

float lines(vec2 p, float spacing, vec2 pixel) {
  vec2 covered = coverage(mod(p, spacing), pixel);
  return max(covered.x, covered.y);
}

void main() {
  // The coordinates in the plane, and the axes they belong to
  ivec2 axes  = v_Plane == 0 ? ivec2(1, 2) : v_Plane == 1 ? ivec2(0, 2) : ivec2(0, 1);
  vec2 p      = vec2(v_Pos[axes.x], v_Pos[axes.y]);
  vec2 camera = vec2(u_CameraPos[axes.x], u_CameraPos[axes.y]);

  vec2 pixel = vec2(length(vec2(dFdx(p.x), dFdy(p.x))), length(vec2(dFdx(p.y), dFdy(p.y))));

  // Cells become ten times larger whenever they would be too small on the screen
  float level  = max(0.0, log2(length(pixel) * u_MinCellPixels / u_CellSize) / log2(10.0) + 1.0);
  float fading = fract(level);
  float cell   = u_CellSize * pow(10.0, floor(level));

  float small  = lines(p, cell, pixel);
  float medium = lines(p, cell * 10.0, pixel);
  float large  = lines(p, cell * 100.0, pixel);

  vec4 color;
  if (large > 0.0) {
    // A line where one coordinate is zero is the axis of the other one
    vec2 axis = coverage(p, pixel);
    color     = axis.y > 0.0 ? u_AxisColors[axes.x] : axis.x > 0.0 ? u_AxisColors[axes.y] : u_MajorColor;
    color.a *= large;
  } else if (medium > 0.0) {
    color = mix(u_MajorColor, u_MinorColor, fading);
    color.a *= medium;
  } else {
    color = u_MinorColor;
    color.a *= small * (1.0 - fading);
  }
  color.a *= 1.0 - clamp(length(p - camera) / v_Radius, 0.0, 1.0);

  if (color.a <= 0.0) {
    discard;  // do not hide what is drawn later behind the gaps
  }
  o_Color = color;
}
