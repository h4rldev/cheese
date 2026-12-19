/***********************************/

#include <htils/arena.h>
#include <htils/darray.h>
#include <htils/string.h>

#include <cheese/debug.h>
#include <cheese/types.h>

#include <cheese/core/semantics.h>

#include <cheese/render/draw.h>
#include <cheese/render/font.h>

#include <cheese/style/theme.h>

/***********************************/

void cheese_debug_overlay(cheese_t *cheese, cheese_font_t *font) {
  if (!cheese || !cheese->semantics_nodes)
    return;

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_color_t outline_color =
      pal ? pal->error : cheese_color_rgba(255, 0, 200, 255);
  cheese_color_t text_color =
      pal ? pal->on_surface : cheese_color_rgba(255, 255, 0, 255);

  u64 count = da_len(cheese->semantics_nodes);
  for (u64 i = 1; i < count; i++) {
    cheese_semantics_node_t *node = &cheese->semantics_nodes[i];
    if (node->bounds.w == 0 || node->bounds.h == 0)
      continue;

    f32 x = (f32)node->bounds.x;
    f32 y = (f32)node->bounds.y;
    f32 w = (f32)node->bounds.w;
    f32 h = (f32)node->bounds.h;

    cheese_draw_line(cheese, x, y, x + w, y, 1.0f, outline_color);
    cheese_draw_line(cheese, x, y + h, x + w, y + h, 1.0f, outline_color);
    cheese_draw_line(cheese, x, y, x, y + h, 1.0f, outline_color);
    cheese_draw_line(cheese, x + w, y, x + w, y + h, 1.0f, outline_color);

    if (!font)
      continue;

    const cstr *name = node->name ? node->name : node->key;
    const cstr *label = cheese_semantics_format(
        cheese, "%s %s", cheese_semantics_role_name(node->role),
        name ? name : "");
    string *text = string_from_cstr(cheese->frame_arena, label);

    cheese_draw_text(cheese, x, y - 2.0f, text, font, text_color, 0.8f);
  }
}

void cheese_debug_monitor(cheese_t *cheese, cheese_font_t *font, f32 x, f32 y,
                          f32 box_w, f32 box_h, cheese_alignment_t align_x,
                          cheese_alignment_t align_y, f32 margin,
                          cheese_debug_page_t page,
                          const cheese_debug_metrics_t *metrics) {
  if (!cheese || !font || !metrics)
    return;

  string *fixed_rows[11];
  string **rows = fixed_rows;
  u32 count = 11;
  f32 max_w = 0.0f;

  if (page == CHEESE_DEBUG_PAGE_ARENAS) {
    u32 n = metrics->arenas ? metrics->arena_count : 0;
    if (n == 0) {
      count = 1;
      fixed_rows[0] = string_from_cstr(cheese->frame_arena, "no arena data");
    } else {
      count = n;
      rows = arena_alloc_zeroed(cheese->frame_arena, string *, count);
      for (u32 i = 0; i < count; i++) {
        const cheese_debug_arena_t *arena = &metrics->arenas[i];
        char row[96];
        snprintf(row, sizeof(row), "%-18.18s %7.2f MiB (peak %.2f)",
                 arena->name ? arena->name : "arena", arena->used_mib,
                 arena->peak_mib);
        rows[i] = string_from_cstr(cheese->frame_arena, row);
      }
    }
  } else {
    char row_buf[11][64];
    snprintf(row_buf[0], sizeof(row_buf[0]), "CPU               %.1f %%",
             metrics->cpu_pct);
    snprintf(row_buf[1], sizeof(row_buf[1]), "GPU work          %.2f ms",
             metrics->gpu_ms);
    snprintf(row_buf[2], sizeof(row_buf[2]), "GPU / budget      %.1f %%",
             metrics->gpu_pct);
    snprintf(row_buf[3], sizeof(row_buf[3]), "FPS               %.1f",
             metrics->fps);
    snprintf(row_buf[4], sizeof(row_buf[4]), "frame             %.2f ms",
             metrics->frame_ms);
    snprintf(row_buf[5], sizeof(row_buf[5]), "draws             %u",
             metrics->draws);
    snprintf(row_buf[6], sizeof(row_buf[6]),
             "GPU heap (app)    %.1f / %.1f MiB", metrics->vram_used_mib,
             metrics->vram_total_mib);
    snprintf(row_buf[7], sizeof(row_buf[7]), "GPU budget        %.1f MiB%s",
             metrics->vram_budget_mib,
             metrics->memory_budget_valid ? "" : " (n/a)");
    snprintf(row_buf[8], sizeof(row_buf[8]), "RSS               %.1f MiB",
             metrics->rss_mib);
    snprintf(row_buf[9], sizeof(row_buf[9]), "PSS               %.1f MiB",
             metrics->pss_mib);

    f32 arena_total_mib = 0.0f;
    if (metrics->arenas)
      for (u32 i = 0; i < metrics->arena_count; i++)
        arena_total_mib += metrics->arenas[i].used_mib;

    if (metrics->arenas && metrics->arena_count > 0)
      snprintf(row_buf[10], sizeof(row_buf[10]), "Arena             %.2f MiB",
               arena_total_mib);
    else
      snprintf(row_buf[10], sizeof(row_buf[10]), "Arena             n/a");

    for (u32 i = 0; i < count; i++)
      rows[i] = string_from_cstr(cheese->frame_arena, row_buf[i]);
  }

  f32 s = font->scale > 0.0f ? font->scale : 1.0f;
  f32 asc = (f32)font->base_ascender * s;
  f32 desc = (f32)font->base_descender * s;
  f32 line_h = (f32)font->base_line_height * s;
  if (line_h <= 0.0f)
    line_h = 16.0f;
  if (asc <= 0.0f)
    asc = line_h;

  for (u32 i = 0; i < count; i++) {
    f32 w = cheese_font_measure_text(font, rows[i]);
    if (w > max_w)
      max_w = w;
  }

  b32 arenas_page = page == CHEESE_DEBUG_PAGE_ARENAS;
  const cstr *title_text = arenas_page ? "Arenas (2/2)" : "Overview (1/2)";
  string *title = string_from_cstr(cheese->frame_arena, title_text);
  f32 title_w = cheese_font_measure_text(font, title);
  f32 title_pad_x = 8.0f;
  f32 title_pad_y = 4.0f;
  f32 title_h = asc - desc + title_pad_y * 2.0f;
  f32 title_box_w = title_w + title_pad_x * 2.0f;

  f32 pad_x = arenas_page ? 12.0f : 8.0f;
  f32 pad_y = pad_x;
  f32 row_gap = arenas_page ? 2.0f : 0.0f;
  f32 row_step = line_h + row_gap;
  f32 header_gap = 6.0f;
  f32 content_w = title_box_w > max_w ? title_box_w : max_w;
  f32 rows_h = asc - desc + (f32)(count - 1) * row_step;
  f32 w = content_w + pad_x * 2.0f;
  f32 h = pad_y * 2.0f + title_h + header_gap + rows_h;

  f32 px = x, py = y;
  switch (align_x) {
  case CHEESE_ALIGN_CENTER:
    px = x + (box_w - w) * 0.5f;
    break;
  case CHEESE_ALIGN_END:
    px = x + box_w - w - margin;
    break;
  default:
    px = x + margin;
    break;
  }
  switch (align_y) {
  case CHEESE_ALIGN_CENTER:
    py = y + (box_h - h) * 0.5f;
    break;
  case CHEESE_ALIGN_END:
    py = y + box_h - h - margin;
    break;
  default:
    py = y + margin;
    break;
  }

  const cheese_theme_t *pal = cheese_theme_palette(cheese);
  cheese_color_t panel = pal ? ((pal->background & 0x00FFFFFFu) | 0xD9000000u)
                             : cheese_color_rgba(0, 0, 0, 51);
  cheese_color_t text_color =
      pal ? pal->on_surface : cheese_color_rgba(230, 230, 230, 255);
  cheese_color_t title_bg =
      pal ? pal->primary : cheese_color_rgba(98, 0, 238, 255);
  cheese_color_t title_fg =
      pal ? pal->on_primary : cheese_color_rgba(255, 255, 255, 255);

  cheese_draw_rect(cheese, (cheese_corners_t){4.0f, 4.0f, 4.0f, 4.0f}, px, py,
                   w, h, cheese_gradient_solid(panel));

  f32 title_y = py + pad_y;
  cheese_draw_rect(cheese, (cheese_corners_t){4.0f, 4.0f, 4.0f, 4.0f},
                   px + pad_x, title_y, title_box_w, title_h,
                   cheese_gradient_solid(title_bg));
  cheese_draw_text(cheese, px + pad_x + title_pad_x,
                   title_y + title_pad_y + asc, title, font, title_fg, 1.0f);

  f32 baseline = title_y + title_h + header_gap + asc;
  for (u32 i = 0; i < count; i++)
    cheese_draw_text(cheese, px + pad_x, baseline + (f32)i * row_step, rows[i],
                     font, text_color, 1.0f);
}
