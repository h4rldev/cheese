/***********************************/

#include <assert.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese.h>

#include <cheese/render/internal.h>

/***********************************/

static void stub(void *userdata) { (void)userdata; }

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub,
    .flush_draws = stub,
};

int main(void) {
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(frame);
  cheese_input_t input = {0};

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);

  cheese_font_size_variant_t variant = {0};
  variant.line_height = 20;
  cheese_font_t font = {0};
  font.active_variant = &variant;

  cheese_style_t style = cheese_style_new();
  assert(cheese_text_line_height(&cheese, &style, &font) == 20.0f &&
         "an absent multiplier keeps the natural line height");
  assert(cheese_text_line_height(&cheese, &style, null) == 0.0f);

  cheese_style_set_text_line_height(&cheese, &style, 1.5f);
  assert(cheese_text_line_height(&cheese, &style, &font) == 30.0f);

  cheese_style_set_text_line_height(&cheese, &style, 0.0f);
  assert(cheese_text_line_height(&cheese, &style, &font) == 20.0f &&
         "a non-positive multiplier keeps the natural line height");

  cheese_style_set_text_line_height(&cheese, &style, 0.5f);
  assert(cheese_text_line_height(&cheese, &style, &font) == 10.0f);

  cheese_style_set_text_line_height_inherit(&cheese, &style);
  cheese_prop_t prop;
  assert(!cheese_style_prop_get(&style, cheese.core_props.text_line_height,
                                &prop) &&
         "inherit removes the multiplier");
  assert(cheese_text_line_height(&cheese, &style, &font) == 20.0f);

  cheese_style_t role = cheese_style_new();
  cheese_style_set_text_line_height(&cheese, &role, 2.0f);
  cheese_style_role_register(&cheese, CHEESE_ROLE_LABEL, role);

  cheese_style_t scope = cheese_style_new();
  cheese_style_set_text_line_height(&cheese, &scope, 0.25f);
  cheese_push_style(&cheese, scope);

  cheese_style_t out;
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_LABEL, null, null);
  assert(cheese_text_line_height(&cheese, &out, &font) == 5.0f &&
         "an inherited multiplier reaches a descendant");

  cheese_style_t explicit = cheese_style_new();
  cheese_style_set_text_line_height(&cheese, &explicit, 0.5f);
  cheese_style_resolve_scoped(&cheese, &out, CHEESE_ROLE_LABEL, null,
                              &explicit);
  assert(cheese_text_line_height(&cheese, &out, &font) == 10.0f &&
         "explicit beats the inherited multiplier");

  cheese_pop_style(&cheese);
  cheese_end(&cheese);
  arena_free(frame);
  return 0;
}
