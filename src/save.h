#ifndef SAVE_H
#define SAVE_H

#include "genesis.h"

#define AI_LEVELS 5

typedef struct {
  u16 wins[AI_LEVELS];
  u16 losses[AI_LEVELS];
  u16 draws[AI_LEVELS];
  u8 soundEnabled;
  u8 hintsEnabled;
  u8 themeIndex;
  u8 bgmIndex;
  u8 tourneyCleared;
  u16 puzzlesClearedMask;
  u16 elo;
  u8 winStreak;
  u8 bestStreak;
  u8 unlockedRivalsMask;
  u8 discSkin;
} SaveData;

typedef struct {
  u8 gameMode;
  u8 aiLevel;
  u8 tourneyStage;
  u8 puzzleIndex;
  u8 puzzleMovesLeft;
  u8 humanColor;
  u8 startOpt;
  u8 timeOpt;
  u8 currentPlayer;
  u8 lastMove;
  u8 cursorRow;
  u8 cursorCol;
  u8 shieldPos;
  u8 shieldOwner;
  u8 arcadeSkill;
  u8 skillUsed;
  u8 consecutivePasses;
  u8 bestFlipCount;
  u8 bestFlipMove;
  u8 historyLen;
  u32 timeBlack;
  u32 timeWhite;
  u8 board[64];
  u8 startBoard[64];
  u8 bonusMask[64];
  u8 historyPos[64];
  u8 historyPlayer[64];
  s8 scoreDiffHist[64];
} SuspendData;

extern SaveData saveData;

void save_load(void);
void save_store(void);
void save_record_match(u8 aiLevel, s8 outcome);
const char *save_rank_name(u16 elo);

bool save_has_suspend(void);
bool save_suspend_peek(u8 *outMode, u8 *outAiLvl, u16 *outBlk, u16 *outWht);
void save_suspend_store(const SuspendData *s);
bool save_suspend_load(SuspendData *out);
void save_suspend_clear(void);
void save_reset_all(void);

#endif /* SAVE_H */
