#ifndef AUDIO_H
#define AUDIO_H

#include "genesis.h"

typedef enum {
  SFX_CURSOR = 0,
  SFX_PLACE,
  SFX_FLIP,
  SFX_CORNER,
  SFX_COACH,
  SFX_INVALID,
  SFX_PASS,
  SFX_UNDO,
  SFX_HURRY,
  SFX_WIN,
  SFX_LOSE,
  SFX_MENU,
  SFX_SPLASH
} SoundEffect;

#define NUM_GAME_BGMS 6

typedef enum {
  BGM_NONE = 0,
  BGM_TITLE,
  BGM_GAME_ZEN,
  BGM_GAME_BOSSA,
  BGM_GAME_SWING,
  BGM_GAME_BLITZ,
  BGM_HURRY,
  BGM_RIVAL_NYX,
  BGM_RIVAL_BOSS
} BgmTrack;

void audio_init(void);
void audio_set_enabled(bool enabled);
void audio_set_bgm(BgmTrack track);
BgmTrack audio_get_bgm(void);
BgmTrack audio_game_bgm_track(u8 bgmIndex);
BgmTrack audio_rival_bgm_track(u8 aiLevel);
BgmTrack audio_resolve_game_bgm(u8 bgmIndex, u8 aiLevel);
const char *audio_game_bgm_name(u8 bgmIndex);
void audio_play_sfx(SoundEffect sfx, u8 param);
void audio_update(void);

#endif /* AUDIO_H */
