#version 450

layout(location = 0) out vec4 out_color;
layout(binding = 0) uniform sampler2D u_texture;

layout(push_constant) uniform Push {
  vec4 region;
  vec2 extent;
  vec2 dir;
  float blur;
  float radius_tl;
  float radius_tr;
  float radius_bl;
  float radius_br;
}
push;

void main() {
  vec2 p = gl_FragCoord.xy;
  vec4 color = texture(u_texture, p / push.extent);

  vec2 half_size = push.region.zw * 0.5;
  vec2 center = push.region.xy + half_size;

  vec2 local = p - center;
  float r = local.x > 0.0 ? (local.y > 0.0 ? push.radius_br : push.radius_tr)
                          : (local.y > 0.0 ? push.radius_bl : push.radius_tl);
  vec2 q = abs(local) - half_size + vec2(r);

  float dist = min(max(q.x, q.y), 0.0) + length(max(q, vec2(0.0))) - r;
  float mask = 1.0 - smoothstep(-1.0, 1.0, dist);

  out_color = vec4(color.rgb, mask);
}
