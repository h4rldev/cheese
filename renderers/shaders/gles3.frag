#version 300 es

precision highp float;

in vec2 v_uv;
in vec4 v_color;
in vec2 v_pos;

out vec4 frag;

uniform sampler2D u_tex;
uniform int u_use_tex;
uniform int u_clip_enabled;
uniform vec4 u_clip_rect;
uniform vec4 u_clip_radii;

float box_sdf(vec2 p, vec2 center, vec2 half_size, vec4 radii) {
  vec2 local = p - center;
  float r = radii.x;

  if (local.x >= 0.0 && local.y < 0.0)
    r = radii.y;
  else if (local.x >= 0.0 && local.y >= 0.0)
    r = radii.z;
  else if (local.x < 0.0 && local.y >= 0.0)
    r = radii.w;

  vec2 h = max(half_size - vec2(r), vec2(0.0));
  vec2 q = abs(local) - h;
  return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void main() {
  vec4 color = v_color;
  if (u_use_tex != 0)
    color *= texture(u_tex, v_uv);

  if (u_clip_enabled != 0) {
    vec2 center = u_clip_rect.xy + u_clip_rect.zw * 0.5;
    vec2 half_size = u_clip_rect.zw * 0.5;
    float sd = box_sdf(v_pos, center, half_size, u_clip_radii);
    color.a *= clamp(0.5 - sd, 0.0, 1.0);
    if (color.a <= 0.0)
      discard;
  }

  frag = color;
}
