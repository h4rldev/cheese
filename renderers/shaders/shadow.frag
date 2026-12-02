#version 450

layout(location = 0) in vec2 fragUV;
layout(location = 1) in vec4 fragColor;

layout(location = 0) out vec4 outColor;

layout(push_constant) uniform Push {
  vec4 transform0;
  vec4 transform1;
  vec4 clip_rect;
  vec4 clip_radii;
  vec4 rect;
  vec4 radii;
  vec4 params; // x = blur
}
pc;

float cheese_clip_coverage(vec2 p) {
  if (pc.clip_rect.z <= 0.0 || pc.clip_rect.w <= 0.0)
    return 1.0;
  vec2 half_size = pc.clip_rect.zw * 0.5;
  vec2 q = p - (pc.clip_rect.xy + half_size);
  float r = q.x < 0.0 ? (q.y < 0.0 ? pc.clip_radii.x : pc.clip_radii.z)
                      : (q.y < 0.0 ? pc.clip_radii.y : pc.clip_radii.w);
  r = min(r, min(half_size.x, half_size.y));
  vec2 d = abs(q) - half_size + vec2(r);
  float sd = length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;
  return clamp(0.5 - sd, 0.0, 1.0);
}

void main() {
  float coverage = cheese_clip_coverage(gl_FragCoord.xy);
  if (coverage <= 0.0)
    discard;

  vec2 half_size = pc.rect.zw * 0.5;
  vec2 q = gl_FragCoord.xy - (pc.rect.xy + half_size);
  float r = q.x < 0.0 ? (q.y < 0.0 ? pc.radii.x : pc.radii.z)
                      : (q.y < 0.0 ? pc.radii.y : pc.radii.w);
  r = min(r, min(half_size.x, half_size.y));
  vec2 d = abs(q) - half_size + vec2(r);
  float sd = length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;

  // A box shadow is painted outside the box only: under a translucent fill it
  // would tint the surface it belongs to.
  if (sd < 0.0)
    discard;

  float blur = max(pc.params.x, 0.75);
  float alpha = 1.0 - smoothstep(0.0, blur, sd);
  alpha *= coverage;
  if (alpha <= 0.0)
    discard;
  outColor = vec4(fragColor.rgb, fragColor.a * alpha);
}
