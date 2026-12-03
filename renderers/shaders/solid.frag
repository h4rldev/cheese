#version 450

layout(location = 0) in vec2 fragUV;
layout(location = 1) in vec4 fragColor;

layout(location = 0) out vec4 outColor;

layout(push_constant) uniform Push {
  vec4 pad0;
  vec4 pad1;
  vec4 rect;
  vec4 radii;
  vec4 shadow0;
  vec4 shadow1;
  vec4 shadow2;
  vec4 fill_rect;
  vec4 fill_radii;
  vec4 fill_params;
}
push;

const int SHAPE_BOX = 0;
const int SHAPE_CAPSULE = 1;
const int SHAPE_ARC = 2;
const int SHAPE_RING = 3;

const float TAU = 6.28318530718;

float cheese_box_distance(vec2 p, vec4 box, vec4 radii) {
  vec2 half_size = box.zw * 0.5;
  vec2 q = p - (box.xy + half_size);
  float r = q.x < 0.0 ? (q.y < 0.0 ? radii.x : radii.z)
                      : (q.y < 0.0 ? radii.y : radii.w);
  r = min(r, min(half_size.x, half_size.y));
  vec2 d = abs(q) - half_size + vec2(r);
  return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;
}

float cheese_box_coverage(vec2 p, vec4 box, vec4 radii) {
  if (box.z <= 0.0 || box.w <= 0.0)
    return 1.0;
  return clamp(0.5 - cheese_box_distance(p, box, radii), 0.0, 1.0);
}

float cheese_capsule_coverage(vec2 p) {
  vec2 a = push.fill_rect.xy;
  vec2 ba = push.fill_rect.zw - a;
  vec2 pa = p - a;
  float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
  return clamp(0.5 - (length(pa - ba * h) - push.fill_radii.x), 0.0, 1.0);
}

float cheese_arc_coverage(vec2 p) {
  float radius = push.fill_rect.z;
  float thickness = min(push.fill_rect.w, radius);
  float start = push.fill_radii.x;
  float end = push.fill_radii.y;

  vec2 d = p - push.fill_rect.xy;
  float dist = length(d);

  float half_t = thickness * 0.5;
  float sd =
      thickness <= 0.0 ? dist - radius : abs(dist - (radius - half_t)) - half_t;

  if (end - start < TAU - 1e-3) {
    sd = max(sd, -dot(d, vec2(-sin(start), cos(start))));
    sd = max(sd, dot(d, vec2(-sin(end), cos(end))));
  }

  return clamp(0.5 - sd, 0.0, 1.0);
}

float cheese_ring_coverage(vec2 p) {
  float width = push.fill_params.y;
  if (width <= 0.0)
    return 0.0;

  vec4 inner = push.fill_rect;
  inner.xy += vec2(width);
  inner.zw -= vec2(width * 2.0);
  vec4 inner_radii = max(push.fill_radii - vec4(width), vec4(0.0));

  return cheese_box_coverage(p, push.fill_rect, push.fill_radii) *
         (1.0 - cheese_box_coverage(p, inner, inner_radii));
}

void main() {
  vec2 p = gl_FragCoord.xy;
  int mode = int(push.fill_params.x + 0.5);

  float fill;
  if (mode == SHAPE_CAPSULE)
    fill = cheese_capsule_coverage(p);
  else if (mode == SHAPE_ARC)
    fill = cheese_arc_coverage(p);
  else if (mode == SHAPE_RING)
    fill = cheese_ring_coverage(p);
  else
    fill = cheese_box_coverage(p, push.fill_rect, push.fill_radii);

  float coverage = cheese_box_coverage(p, push.rect, push.radii) * fill;
  if (coverage <= 0.0)
    discard;
  outColor = vec4(fragColor.rgb, fragColor.a * coverage);
}
