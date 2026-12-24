/***********************************/

#include <string.h>

#include <htils/arena.h>
#include <htils/atomic_types.h>
#include <htils/basictypes.h>
#include <htils/string.h>
#include <htils/stringmap.h>
#include <htils/thread.h>

#include <cheese/log.h>
#include <cheese/types.h>

#include <cheese/style/internal.h>

/***********************************/

static arena_t *g_prop_arena;
static stringmap_t *g_prop_registry;
static htils_mutex_t g_prop_registry_mtx;
static atomic_flag g_prop_registry_lock = ATOMIC_FLAG_INIT;
static atomic_b32 g_prop_registry_ready = ATOMIC_VAR_INIT(false);
static u8 *g_prop_kinds;
static u32 *g_prop_sizes;
static u32 g_prop_kind_cap;
static u32 g_prop_next = 1;

//
//
//

/**
 * @brief Initialize the process-wide property registry exactly once.
 *
 * @return True when the registry is ready.
 */
static b32 cheese_prop_registry_init(void) {
  if (atomic_load(&g_prop_registry_ready))
    return true;

  while (atomic_flag_test_and_set_explicit(&g_prop_registry_lock,
                                           memory_order_acquire))
    ;

  b32 ready = atomic_load(&g_prop_registry_ready);
  if (!ready) {
    g_prop_arena = arena_new(MiB(4), MiB(1));
    if (g_prop_arena) {
      g_prop_registry = sm_new(g_prop_arena, 64);
      if (htils_mutex_init(&g_prop_registry_mtx)) {
        g_prop_next = 1;
        atomic_store(&g_prop_registry_ready, true);
        ready = true;
      }
    }
  }

  atomic_flag_clear_explicit(&g_prop_registry_lock, memory_order_release);
  return ready;
}

//
//
//

/**
 * @brief Grow the process-wide id-to-kind table.
 *
 * @param count Minimum number of ids the table must hold.
 *
 * @return True when the table has room.
 */
static b32 cheese_prop_kinds_reserve(u32 count) {
  if (count <= g_prop_kind_cap)
    return true;

  u32 cap = g_prop_kind_cap ? g_prop_kind_cap : 64;
  while (cap < count)
    cap *= 2;

  u8 *kinds = arena_alloc(g_prop_arena, u8, cap);
  u32 *sizes = arena_alloc(g_prop_arena, u32, cap);
  if (!kinds || !sizes)
    return false;

  if (g_prop_kinds && g_prop_kind_cap) {
    memcpy(kinds, g_prop_kinds, g_prop_kind_cap);
    memcpy(sizes, g_prop_sizes, g_prop_kind_cap * sizeof(u32));
  }

  g_prop_kinds = kinds;
  g_prop_sizes = sizes;
  g_prop_kind_cap = cap;
  return true;
}

//
//
//

cheese_prop_t *cheese_style_prop_find(cheese_style_t *style, u32 prop) {
  if (!style)
    return null;

  for (u32 i = 0; i < style->prop_count; i++)
    if (style->props[i].id == prop)
      return &style->props[i];

  return null;
}

void cheese_style_prop_put(arena_t *arena, cheese_style_t *style,
                           cheese_prop_t value) {
  if (!arena || !style || value.id == 0)
    return;

  u32 n = style->prop_count;
  u32 out = 0;

  u32 capacity = n + 1;
  cheese_prop_t *grown = arena_alloc(arena, cheese_prop_t, capacity);
  for (u32 i = 0; i < n; i++) {
    if (style->props[i].id == value.id)
      continue;

    grown[out++] = style->props[i];
  }

  grown[out++] = value;

  style->props = grown;
  style->prop_count = out;
}

u32 cheese_prop_registry_register(const cstr *name, cheese_prop_kind_t kind,
                                  u32 size) {
  if (!cheese_prop_registry_init()) {
    cheese_log_error("cheese_style_prop_register: Registry unavailable");
    return 0;
  }

  string key = string_slice_from_cstr((u8 *)name, strlen(name));
  htils_mutex_lock(&g_prop_registry_mtx);

  cheese_style_prop_def_t *existing = sm_get(g_prop_registry, &key);
  if (existing) {
    u32 id = existing->id;
    u8 existing_kind = existing->kind;
    u32 existing_size = g_prop_sizes[id - 1];

    if (existing_kind != (u8)kind) {
      htils_mutex_unlock(&g_prop_registry_mtx);
      cheese_log_error("cheese_style_prop_register: '%s' already registered "
                       "with a different kind",
                       name);
      return 0;
    }

    if (size && (existing_size == 0 || existing_size == size)) {
      if (existing_size == 0)
        g_prop_sizes[id - 1] = size;
    } else if (size && existing_size != size) {
      htils_mutex_unlock(&g_prop_registry_mtx);
      cheese_log_error("cheese_style_prop_register: '%s' already registered "
                       "with a different payload size",
                       name);
      return 0;
    }

    htils_mutex_unlock(&g_prop_registry_mtx);
    return id;
  }

  u32 id = g_prop_next;
  if (!cheese_prop_kinds_reserve(id)) {
    htils_mutex_unlock(&g_prop_registry_mtx);
    cheese_log_error("cheese_style_prop_register: Out of registry memory");
    return 0;
  }

  cheese_style_prop_def_t def = {.id = id, .kind = (u8)kind};
  if (sm_insert(g_prop_registry, &key, &def) == NOT_FOUND) {
    htils_mutex_unlock(&g_prop_registry_mtx);
    cheese_log_error("cheese_style_prop_register: Out of registry memory");
    return 0;
  }

  g_prop_kinds[id - 1] = (u8)kind;
  g_prop_sizes[id - 1] = size;
  g_prop_next = id + 1;
  htils_mutex_unlock(&g_prop_registry_mtx);
  return id;
}

b32 cheese_prop_registry_kind(u32 prop, cheese_prop_kind_t *kind) {
  if (!prop || !cheese_prop_registry_init())
    return false;

  htils_mutex_lock(&g_prop_registry_mtx);
  b32 found = prop - 1 < g_prop_kind_cap && prop < g_prop_next &&
              g_prop_kinds[prop - 1] < CHEESE_PROP_KIND_COUNT;
  if (found && kind)
    *kind = (cheese_prop_kind_t)g_prop_kinds[prop - 1];

  htils_mutex_unlock(&g_prop_registry_mtx);
  return found;
}

b32 cheese_prop_registry_find(const cstr *name, u32 *id,
                              cheese_prop_kind_t *kind) {
  if (!name || !*name || !cheese_prop_registry_init())
    return false;

  string key = string_slice_from_cstr((u8 *)name, strlen(name));
  htils_mutex_lock(&g_prop_registry_mtx);
  cheese_style_prop_def_t *def = sm_get(g_prop_registry, &key);
  b32 found = def != null;
  if (found) {
    if (id)
      *id = def->id;
    if (kind)
      *kind = (cheese_prop_kind_t)def->kind;
  }
  htils_mutex_unlock(&g_prop_registry_mtx);
  return found;
}

u32 cheese_prop_payload_size(u32 prop) {
  if (!prop || !cheese_prop_registry_init())
    return 0;

  htils_mutex_lock(&g_prop_registry_mtx);
  u32 size = prop - 1 < g_prop_kind_cap && prop < g_prop_next
                 ? g_prop_sizes[prop - 1]
                 : 0;
  htils_mutex_unlock(&g_prop_registry_mtx);
  return size;
}

cheese_prop_t cheese_style_prop_copy_payload(arena_t *arena,
                                             cheese_prop_t value) {
  if (!arena || value.kind != CHEESE_PROP_PTR || !value.ptr)
    return value;

  u32 size = cheese_prop_payload_size(value.id);
  if (!size)
    return value;

  void *copy = arena_alloc(arena, u8, size);
  if (!copy) {
    value.ptr = null;
    return value;
  }

  memcpy(copy, value.ptr, size);
  value.ptr = copy;
  return value;
}

cheese_color_t cheese_style_state_color(const cheese_style_t *style,
                                        u32 state) {
  if (!style)
    return 0;
  if (state & CHEESE_STATE_DISABLED)
    if (style->disabled_color)
      return style->disabled_color;
  if (state & CHEESE_STATE_PRESSED)
    if (style->pressed_color)
      return style->pressed_color;
  if (state & CHEESE_STATE_HOVERED)
    if (style->hover_color)
      return style->hover_color;
  if (state & CHEESE_STATE_FOCUSED)
    if (style->focus_color)
      return style->focus_color;
  return 0;
}
