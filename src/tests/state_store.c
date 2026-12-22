/***********************************/

#include <assert.h>
#include <string.h>

#include <htils/arena.h>
#include <htils/basictypes.h>

#include <cheese/types.h>

#include <cheese/core/init.h>
#include <cheese/core/state.h>

/***********************************/

static void stub_flush(void *userdata) { (void)userdata; }

//
//
//

static cheese_renderer_t g_renderer = {
    .flush_deferred = stub_flush,
    .flush_draws = stub_flush,
};

//
//
//

typedef struct {
  cheese_state_store_t *store;
  cheese_state_t *target;
  u64 other_id;
  u64 new_id;
  u32 calls;
  u32 new_calls;
} dispatch_ctx_t;

//
//
//

static void on_count(cheese_state_t *state, void *userdata) {
  (void)state;
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->calls++;
}

//
//
//

static void on_self_unsub(cheese_state_t *state, void *userdata) {
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->calls++;
  cheese_state_unsubscribe(state, ctx->new_id);
}

//
//
//

static void on_unsub_other(cheese_state_t *state, void *userdata) {
  (void)state;
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->calls++;
  cheese_state_unsubscribe(ctx->target, ctx->other_id);
}

//
//
//

static void on_new(cheese_state_t *state, void *userdata) {
  (void)state;
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->new_calls++;
}

//
//
//

static void on_subscribe_during(cheese_state_t *state, void *userdata) {
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->calls++;
  if (ctx->new_id == 0) {
    cheese_state_set_i32(state, cheese_state_get_i32(state) + 1);
    ctx->new_id = cheese_state_subscribe(state, on_new, ctx);
  }
}

//
//
//

static void on_create_state(cheese_state_t *state, void *userdata) {
  (void)state;
  dispatch_ctx_t *ctx = (dispatch_ctx_t *)userdata;
  ctx->calls++;
  if (ctx->new_id == 0) {
    cheese_state_t *created =
        cheese_state_i32(ctx->store, "created-during-dispatch", 7);
    ctx->new_id = created ? 1 : 0;
  }
}

//
//
//

int main(void) {
  arena_t *persistent = arena_new(MiB(16), MiB(1));
  arena_t *frame = arena_new(MiB(16), MiB(1));
  cheese_t cheese = cheese_default(persistent);
  cheese_input_t input = {0};

  cheese_state_t *value = cheese_state_f32(cheese.store, "value", 0.0f);
  cheese_state_t *text = cheese_state_str(cheese.store, "text", "one");

  cheese_clear_frame_needed(&cheese);
  cheese_state_set_f32(value, 1.0f);
  assert(!cheese_needs_frame(&cheese) && "an unbound write does not wake");
  assert(cheese_state_generation(cheese.store) == 1);

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(cheese_state_bind_f32(value) == 1.0f);
  assert(strcmp(cheese_state_bind_str(text), "one") == 0);
  cheese_end(&cheese);
  arena_clear(frame);

  cheese_clear_frame_needed(&cheese);
  cheese_state_set_f32(value, 2.0f);
  assert(cheese_needs_frame(&cheese) &&
         "a write after a bound frame still wakes");
  cheese_clear_frame_needed(&cheese);
  cheese_state_set_str(text, "two");
  assert(cheese_needs_frame(&cheese) && "a string write after bind wakes");
  cheese_clear_frame_needed(&cheese);

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  cheese_end(&cheese);
  arena_clear(frame);
  cheese_clear_frame_needed(&cheese);
  cheese_state_set_f32(value, 3.0f);
  cheese_state_set_str(text, "three");
  assert(!cheese_needs_frame(&cheese) &&
         "bindings are cleared at the start of each frame");

  assert(cheese_state_get_f32(value) == 3.0f);
  cheese_state_set_f32(value, 4.0f);
  assert(!cheese_needs_frame(&cheese) && "get_f32 never binds");

  assert(strcmp(cheese_state_get_str(text), "three") == 0);
  cstr *retained = cheese_state_copy_str(text, persistent);
  assert(retained && strcmp(retained, "three") == 0 &&
         "copy_str returns a retained copy");
  cheese_state_set_str(text, "four");
  assert(strcmp(retained, "three") == 0 && "the copy outlives later writes");
  assert(!cheese_needs_frame(&cheese) && "get_str does not bind");

  cheese_begin(&cheese, frame, null, &g_renderer, input, 0.016f);
  assert(strcmp(cheese_state_bind_str(text), "four") == 0);
  cheese_end(&cheese);
  arena_clear(frame);
  cheese_clear_frame_needed(&cheese);
  cheese_state_set_str(text, "five");
  assert(cheese_needs_frame(&cheese) && "bind_str binds string changes");

  arena_t *store_arena = arena_new(MiB(16), MiB(1));
  cheese_state_store_t *store = cheese_state_store_new(store_arena);
  assert(cheese_state_generation(store) == 0);

  cheese_state_t *i = cheese_state_i32(store, "i", 0);
  cheese_state_t *u = cheese_state_u32(store, "u", 0);
  cheese_state_t *f = cheese_state_f32(store, "f", 0.0f);
  cheese_state_t *s = cheese_state_str(store, "s", "");

  cheese_state_set_i32(i, 1);
  assert(cheese_state_generation(store) == 1);
  cheese_state_set_i32(i, 1);
  assert(cheese_state_generation(store) == 1 &&
         "an unchanged write does not bump the generation");
  cheese_state_set_u32(u, 2);
  cheese_state_set_f32(f, 1.5f);
  cheese_state_set_str(s, "a");
  assert(cheese_state_generation(store) == 4);

  cheese_state_batch_begin(store);
  cheese_state_set_i32(i, 2);
  cheese_state_set_u32(u, 3);
  cheese_state_batch_end(store);
  assert(cheese_state_generation(store) == 6 &&
         "a batch does not add an extra generation increment");
  cheese_state_batch_begin(store);
  cheese_state_batch_begin(store);
  cheese_state_set_f32(f, 2.5f);
  cheese_state_batch_end(store);
  cheese_state_batch_end(store);
  assert(cheese_state_generation(store) == 7 &&
         "nested batches count only their writes");
  cheese_state_batch_begin(store);
  cheese_state_batch_end(store);
  assert(cheese_state_generation(store) == 7 && "an empty batch adds nothing");

  cheese_state_bind_i32(i);
  cheese_state_clear_frame_needed(store);
  cheese_state_batch_begin(store);
  cheese_state_set_i32(i, 3);
  assert(!cheese_state_frame_needed(store) &&
         "a batch defers the bound redraw wake");
  cheese_state_batch_end(store);
  assert(cheese_state_frame_needed(store) &&
         "the wake fires when the batch closes");
  cheese_state_clear_frame_needed(store);

  dispatch_ctx_t self_ctx = {0};
  cheese_state_t *self_state = cheese_state_i32(store, "self", 0);
  self_ctx.new_id =
      cheese_state_subscribe(self_state, on_self_unsub, &self_ctx);
  cheese_state_set_i32(self_state, 1);
  cheese_state_dispatch(store);
  assert(self_ctx.calls == 1 && "the handler ran once");
  cheese_state_set_i32(self_state, 2);
  cheese_state_dispatch(store);
  assert(self_ctx.calls == 1 && "a self-unsubscribed handler does not rerun");

  dispatch_ctx_t unsub_ctx = {0};
  dispatch_ctx_t victim_ctx = {0};
  cheese_state_t *other_state = cheese_state_i32(store, "other", 0);
  unsub_ctx.target = other_state;
  cheese_state_subscribe(other_state, on_unsub_other, &unsub_ctx);
  victim_ctx.new_id =
      cheese_state_subscribe(other_state, on_count, &victim_ctx);
  unsub_ctx.other_id = victim_ctx.new_id;
  cheese_state_set_i32(other_state, 1);
  cheese_state_dispatch(store);
  assert(unsub_ctx.calls == 1 && victim_ctx.calls == 0 &&
         "unsubscribing another handler skips it");
  cheese_state_set_i32(other_state, 2);
  cheese_state_dispatch(store);
  assert(unsub_ctx.calls == 2 && victim_ctx.calls == 0);

  dispatch_ctx_t sub_ctx = {0};
  cheese_state_t *sub_state = cheese_state_i32(store, "sub", 0);
  cheese_state_subscribe(sub_state, on_subscribe_during, &sub_ctx);
  cheese_state_set_i32(sub_state, 1);
  cheese_state_dispatch(store);
  assert(sub_ctx.calls == 1 && sub_ctx.new_calls == 0 &&
         "a handler subscribed during dispatch waits for the next dispatch");
  cheese_state_set_i32(sub_state, 3);
  cheese_state_dispatch(store);
  assert(sub_ctx.new_calls == 1 && "the new handler runs on the next dispatch");

  dispatch_ctx_t create_ctx = {0};
  create_ctx.store = store;
  cheese_state_t *create_state = cheese_state_i32(store, "create", 0);
  cheese_state_subscribe(create_state, on_create_state, &create_ctx);
  cheese_state_set_i32(create_state, 1);
  cheese_state_dispatch(store);
  assert(create_ctx.calls == 1 && create_ctx.new_id == 1 &&
         "creating a state during dispatch is safe");
  assert(cheese_state_i32(store, "created-during-dispatch", 0) != null);

  dispatch_ctx_t string_ctx = {0};
  cheese_state_t *string_state = cheese_state_str(store, "notify", "a");
  cheese_state_subscribe(string_state, on_count, &string_ctx);
  cheese_state_set_str(string_state, "b");
  cheese_state_dispatch(store);
  assert(string_ctx.calls == 1 && "a string change notifies subscribers");

  cheese_state_store_destroy(store);
  arena_free(store_arena);

  cheese_destroy(&cheese);
  cheese_destroy(null);
  cheese_state_store_destroy(null);
  arena_free(frame);
  arena_free(persistent);
  return 0;
}
