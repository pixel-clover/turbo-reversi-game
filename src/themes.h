#ifndef THEMES_H
#define THEMES_H

#include "genesis.h"

#define NUM_THEMES 4
#define DEFAULT_THEME_INDEX 3
#define NUM_DISC_SKINS 4

typedef struct {
  const char *name;
  u16 pal[64];
} ThemeDef;

const ThemeDef *themes_get(u8 index);
void themes_apply_disc_skin(u16 *pal64, u8 skinIndex);
const char *themes_disc_skin_name(u8 skinIndex);

#endif /* THEMES_H */
