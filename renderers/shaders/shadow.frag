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
  // x = blur, y = spread, z = mode (0 outer, 1 inset hole, 2 whole box)
  vec4 params;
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

float cheese_round_box_distance(vec2 p, vec4 rect, vec4 radii) {
  vec2 half_size = rect.zw * 0.5;
  vec2 q = p - (rect.xy + half_size);
  float r = q.x < 0.0 ? (q.y < 0.0 ? radii.x : radii.z)
                      : (q.y < 0.0 ? radii.y : radii.w);
  r = min(r, min(half_size.x, half_size.y));
  vec2 d = abs(q) - half_size + vec2(r);
  return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;
}

void main() {
  float coverage = cheese_clip_coverage(gl_FragCoord.xy);
  if (coverage <= 0.0)
    discard;

  float blur = max(pc.params.x, 0.0);
  float alpha = 1.0;

  if (pc.params.z > 1.5) {
    // A spread that consumed the box: shadow edge to edge, the clip rounds it.
  } else if (pc.params.z > 0.5) {
    // Inset: rect and radii describe the unshadowed hole, shifted and eroded by
    // the shadow parameters. Outside the hole (toward the clipped box edge) is
    // shadow; inside it fades to clear over the blur width.
    float sd = cheese_round_box_distance(gl_FragCoord.xy, pc.rect, pc.radii);
    float inside = -sd;
    if (blur > 0.0)
      alpha = 0.5 * (1.0 - tanh(inside * 1.12837917 / max(blur * 0.5, 0.5)));
    else
      alpha = inside <= 0.0 ? 1.0 : 0.0;
  } else {
    // Outer: the box is the surface's own silhouette, so the shadow is removed
    // under it; spread grows the silhouette before the falloff.
    float sd = cheese_round_box_distance(gl_FragCoord.xy, pc.rect, pc.radii);
    sd -= pc.params.y;
    if (sd < 0.0)
      discard;
    if (blur > 0.0)
      alpha = 0.5 * (1.0 - tanh(sd * 1.12837917 / max(blur * 0.5, 0.5)));
  }

  alpha *= coverage;
  if (alpha <= 0.0)
    discard;
  outColor = vec4(fragColor.rgb, fragColor.a * alpha);
}
