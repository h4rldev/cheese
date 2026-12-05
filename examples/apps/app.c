/***********************************/

#include <string.h>

#include "gallery.h"

#include "app.h"

/***********************************/

/** @brief Every example app, in selector order. */
static const example_app_t apps[] = {
    {"gallery", gallery_app_init, gallery_app_tick, gallery_app_draw,
     gallery_app_destroy},
};

//
//
//

const example_app_t *example_app_find(const cstr *name) {
  if (name) {
    for (u32 i = 0; i < (u32)(sizeof(apps) / sizeof(apps[0])); i++)
      if (strcmp(apps[i].name, name) == 0)
        return &apps[i];
  }
  return &apps[0];
}
