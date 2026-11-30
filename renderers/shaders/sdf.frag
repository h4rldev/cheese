#version 450

layout(location = 0) in vec2 fragUV;
layout(location = 1) in vec4 fragColor;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D uTexture;

layout(push_constant) uniform Push {
  vec4 pad0;
  vec4 pad1;
  vec4 rect;
  vec4 radii;
}
clip;

float cheese_clip_coverage(vec2 p) {
  if (clip.rect.z <= 0.0 || clip.rect.w <= 0.0)
    return 1.0;

  vec2 half_size = clip.rect.zw * 0.5;
  vec2 q = p - (clip.rect.xy + half_size);
  float r = q.x < 0.0 ? (q.y < 0.0 ? clip.radii.x : clip.radii.z)
                      : (q.y < 0.0 ? clip.radii.y : clip.radii.w);
  r = min(r, min(half_size.x, half_size.y));
  vec2 d = abs(q) - half_size + vec2(r);
  float sd = length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;
  return clamp(0.5 - sd, 0.0, 1.0);
}

void main() {
  float coverage = cheese_clip_coverage(gl_FragCoord.xy);
  if (coverage <= 0.0)
    discard;

  float d = texture(uTexture, fragUV).r;
  float screen_px = (d - 0.5) / max(fwidth(d), 1e-5);
  float alpha = clamp(screen_px + 0.5, 0.0, 1.0);
  outColor = vec4(fragColor.rgb, fragColor.a * alpha * coverage);
}
