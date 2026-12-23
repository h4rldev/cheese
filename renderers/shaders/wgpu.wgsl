struct vs_in {
  @location(0) pos: vec2<f32>,
  @location(1) uv: vec2<f32>,
  @location(2) color: vec4<f32>,
  @location(3) clip_rect: vec4<f32>,
  @location(4) clip_radii: vec4<f32>,
};

struct vs_out {
  @builtin(position) pos: vec4<f32>,
  @location(0) uv: vec2<f32>,
  @location(1) color: vec4<f32>,
  @location(2) clip_rect: vec4<f32>,
  @location(3) clip_radii: vec4<f32>,
};

@group(0) @binding(0) var smp: sampler;
@group(0) @binding(1) var tex: texture_2d<f32>;

@vertex
fn vs_main(in: vs_in) -> vs_out {
  var out: vs_out;
  out.pos = vec4<f32>(in.pos, 0.0, 1.0);
  out.uv = in.uv;
  out.color = in.color;
  out.clip_rect = in.clip_rect;
  out.clip_radii = in.clip_radii;
  return out;
}

fn box_sdf(p: vec2<f32>, center: vec2<f32>, half_size: vec2<f32>,
           radii: vec4<f32>) -> f32 {
  let local = p - center;
  var r = radii.x;

  if (local.x >= 0.0 && local.y < 0.0) {
    r = radii.y;
  } else if (local.x >= 0.0 && local.y >= 0.0) {
    r = radii.z;
  } else if (local.x < 0.0 && local.y >= 0.0) {
    r = radii.w;
  }

  let h = max(half_size - vec2<f32>(r, r), vec2<f32>(0.0, 0.0));
  let q = abs(local) - h;
  return length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - r;
}

@fragment
fn fs_main(in: vs_out) -> @location(0) vec4<f32> {
  var color = in.color * textureSample(tex, smp, in.uv);

  if (in.clip_radii.x >= 0.0) {
    let center = in.clip_rect.xy + in.clip_rect.zw * 0.5;
    let half_size = in.clip_rect.zw * 0.5;
    let sd = box_sdf(in.pos.xy, center, half_size, in.clip_radii);
    color.a = color.a * clamp(0.5 - sd, 0.0, 1.0);
    if (color.a <= 0.0) {
      discard;
    }
  }

  return color;
}
