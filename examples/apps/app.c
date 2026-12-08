/***********************************/

#include <string.h>

#include "clicker.h"
#include "dashboard.h"
#include "files.h"
#include "gallery.h"
#include "notes.h"
#include "player.h"
#include "settings.h"

#include "app.h"

/***********************************/

#define CHEESE_APP_STR_(x) #x
#define CHEESE_APP_STR(x) CHEESE_APP_STR_(x)

/** @brief The app a backend binary runs when `CHEESE_APP` is unset. */
#ifdef CHEESE_APP_DEFAULT
#define CHEESE_APP_DEFAULT_STR CHEESE_APP_STR(CHEESE_APP_DEFAULT)
#else
#define CHEESE_APP_DEFAULT_STR "gallery"
#endif

/** @brief Every example app, in selector order. */
static const example_app_t apps[] = {
    {"gallery", gallery_app_init, gallery_app_tick, gallery_app_draw,
     gallery_app_destroy},
    {"clicker", clicker_app_init, clicker_app_tick, clicker_app_draw, null},
    {"notes", notes_app_init, null, notes_app_draw, notes_app_destroy},
    {"files", files_app_init, null, files_app_draw, null},
    {"settings", settings_app_init, null, settings_app_draw, null},
    {"player", player_app_init, player_app_tick, player_app_draw,
     player_app_destroy},
    {"dashboard", dashboard_app_init, dashboard_app_tick, dashboard_app_draw,
     null},
};

//
//
//

const example_app_t *example_app_find(const cstr *name) {
  if (!name)
    name = CHEESE_APP_DEFAULT_STR;
  for (u32 i = 0; i < (u32)(sizeof(apps) / sizeof(apps[0])); i++)
    if (strcmp(apps[i].name, name) == 0)
      return &apps[i];
  return &apps[0];
}
