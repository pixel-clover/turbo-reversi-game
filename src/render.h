#ifndef RENDER_H
#define RENDER_H

#include "genesis.h"

void render_init(void);
void render_apply_theme(void);
void render_set_title_cursor(u8 row);
void render_set_pause_cursor(u8 row);
void render_set_gallery_index(u8 idx);
void render_set_jukebox_state(u8 bgmIdx, u8 sfxIdx);
void render_set_savedata_state(u8 row, bool confirming);
void render_frame(void);

#endif /* RENDER_H */
