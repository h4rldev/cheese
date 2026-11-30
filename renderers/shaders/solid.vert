#version 450

layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) in vec4 inColor;

layout(location = 0) out vec2 fragUV;
layout(location = 1) out vec4 fragColor;

layout(push_constant) uniform TransformPush {
  vec4 m0;
  vec4 m1;
}
tp;

void main() {
  vec2 device =
      vec2((inPos.x + 1.0) * 0.5 * tp.m1.z, (1.0 - inPos.y) * 0.5 * tp.m1.w);
  vec2 moved = vec2(tp.m0.x * device.x + tp.m0.z * device.y + tp.m1.x,
                    tp.m0.y * device.x + tp.m0.w * device.y + tp.m1.y);
  gl_Position = vec4((moved.x / tp.m1.z) * 2.0 - 1.0,
                     1.0 - (moved.y / tp.m1.w) * 2.0, 0.0, 1.0);
  fragUV = inUV;
  fragColor = inColor;
}
