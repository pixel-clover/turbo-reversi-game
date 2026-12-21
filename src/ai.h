#ifndef AI_H
#define AI_H

#include "genesis.h"

const char *ai_level_name(u8 level);
const char *ai_short_name(u8 level);
const char *ai_hud_name(u8 level);
const char *ai_title_name(u8 level);
u16 ai_elo(u8 level);
const char *ai_vs_quote(u8 level);
const char *ai_mood_quip(u8 level, u8 mood);
u8 ai_choose_move(const u8 *b, u8 player, u8 level, const u8 *histPos,
                  u8 histLen, u32 *rngSeed);
u8 ai_analyze_position(const u8 *b, u8 player, u8 playedPos,
                       s16 *outPlayedScore, s16 *outBestScore);

#endif /* AI_H */
