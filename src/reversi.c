#include "reversi.h"
#include "ai.h"
#include "audio.h"
#include "puzzles.h"
#include "save.h"

ReversiState gGame;
static SkillHistory skills;

static void record_skill(u8 pos, u8 effect) {
  gGame.coachPos = 255;
  if (skills.count < MAX_SKILLS)
    skills.events[skills.count++] = (SkillEvent){gGame.historyLen, pos, effect};
}

static const s8 DIR_DR[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const s8 DIR_DC[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* 8 balanced 4-move XOT tournament opening sequences */
static const u8 XOT_OPENINGS[8][4] = {
    {19, 18, 26, 20}, /* D3 C3 C4 E3 */
    {19, 34, 45, 20}, /* D3 C5 F6 E3 */
    {19, 34, 43, 20}, /* D3 C5 D6 E3 */
    {19, 18, 26, 34}, /* D3 C3 C4 C5 */
    {26, 18, 19, 20}, /* C4 C3 D3 E3 */
    {37, 29, 20, 43}, /* F5 F4 E3 D6 */
    {44, 29, 18, 26}, /* E6 F4 C3 C4 */
    {19, 20, 29, 34}  /* D3 E3 F4 C5 */
};

static u8 opponent_of(u8 player) {
  return (player == CELL_BLACK) ? CELL_WHITE : CELL_BLACK;
}

static bool is_corner(u8 pos) {
  return (pos == 0 || pos == 7 || pos == 56 || pos == 63);
}

u16 reversi_fps(void) { return IS_PAL_SYSTEM ? 50 : 60; }

static u32 hurry_threshold_frames(void) { return 30UL * (u32)reversi_fps(); }

static u32 initial_time_frames(TimeOption opt) {
  u32 fpm = 60UL * (u32)reversi_fps();
  switch (opt) {
  case TIME_5MIN:
    return 5UL * fpm;
  case TIME_15MIN:
    return 15UL * fpm;
  case TIME_30MIN:
    return 30UL * fpm;
  default:
    return 0;
  }
}

static void spawn_fx(u8 pos, FxKind kind) {
  u8 i;
  for (i = 0; i < MAX_FX; i++) {
    if (!gGame.fx[i].active) {
      gGame.fx[i].active = TRUE;
      gGame.fx[i].kind = kind;
      gGame.fx[i].pos = pos;
      gGame.fx[i].frame = 0;
      gGame.fx[i].tick = 0;
      return;
    }
  }
}

static const u8 ARCADE_PRESETS[3][6] = {
    /* 4 symmetrical obstacles + 2 symmetrical Golden 2x squares */
    {10, 13, 50, 53, 18, 45},
    {19, 20, 43, 44, 25, 38},
    {17, 22, 41, 46, 11, 52}};

static void set_arcade_bonus(u8 preset) {
  gGame.bonusMask[ARCADE_PRESETS[preset][4]] = 1;
  gGame.bonusMask[ARCADE_PRESETS[preset][5]] = 1;
}

u8 reversi_active_ai_level(void) {
  if (gGame.gameMode == GMODE_TOURNEY)
    return (u8)(gGame.tourneyStage + 1);
  return gGame.aiLevel;
}

static void sync_bgm(void) {
  if (gGame.screen == SMODE_TITLE) {
    audio_set_bgm(BGM_TITLE);
  } else if (gGame.screen == SMODE_VS) {
    if (saveData.bgmIndex == 4) {
      audio_set_bgm(BGM_NONE);
    } else {
      audio_set_bgm(audio_rival_bgm_track(reversi_active_ai_level()));
    }
  } else if (gGame.screen == SMODE_PLAYING) {
    BgmTrack chosen =
        audio_resolve_game_bgm(saveData.bgmIndex, reversi_active_ai_level());
    if (chosen == BGM_NONE) {
      audio_set_bgm(BGM_NONE);
    } else {
      bool urgent =
          ((gGame.timeOpt != TIME_NONE || gGame.challenge == BLITZ) &&
           (gGame.timeFrames[CELL_BLACK] <= hurry_threshold_frames() ||
            gGame.timeFrames[CELL_WHITE] <= hurry_threshold_frames()));
      audio_set_bgm(urgent ? BGM_HURRY : chosen);
    }
  } else {
    audio_set_bgm(BGM_NONE);
  }
}

u8 reversi_home_index(void) {
  if (gGame.gameMode == GMODE_SETTINGS)
    return HOME_SETTINGS;
  return gGame.challenge ? GMODE_CONTINUE + gGame.challenge : gGame.gameMode;
}

void reversi_init(void) {
  gGame.challenge = STANDARD;
  gGame.setup = gGame.confirmDefaults = FALSE;
  gGame.blocks = 4;
  gGame.charges = 1;
  gGame.stage = gGame.chapter = 0;
  gGame.screen = SMODE_SPLASH;
  gGame.splashFrames = IS_PAL_SYSTEM ? 138 : 165;
  gGame.gameMode = save_has_suspend() ? GMODE_CONTINUE : GMODE_1P;
  gGame.aiLevel = 2;
  gGame.tourneyStage = 0;
  gGame.puzzleIndex = 0;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_NONE;
  gGame.arcadeSkill = SKILL_SHIELD;
  gGame.shieldPos = 255;
  gGame.rngSeed = 0x12345678UL;
  gGame.coachPos = 255;
  gGame.winner = CELL_EMPTY;
  gGame.boardDirty = TRUE;
  gGame.replayAnalysisValid = FALSE;
  gGame.replayBestMove = 255;
  gGame.replayEvalSwing = 0;
}

u8 reversi_get_flips(const u8 *b, u8 pos, u8 player, u8 *outFlips) {
  u8 opp = opponent_of(player);
  s8 r0, c0;
  u8 d, total = 0;

  if (pos >= BOARD_SIZE || b[pos] != CELL_EMPTY)
    return 0;
  r0 = (s8)(pos >> 3);
  c0 = (s8)(pos & 7);

  for (d = 0; d < 8; d++) {
    s8 r = r0 + DIR_DR[d];
    s8 c = c0 + DIR_DC[d];
    u8 line[8];
    u8 len = 0;

    while (r >= 0 && r < 8 && c >= 0 && c < 8) {
      u8 p = (u8)((r << 3) | c);
      u8 cell = b[p];
      if (b == gGame.board && p == gGame.shieldPos &&
          gGame.shieldOwner == opp) {
        break;
      }
      if (cell == opp) {
        line[len++] = p;
      } else if (cell == player) {
        u8 i;
        for (i = 0; i < len && total < MAX_FLIPS; i++) {
          if (outFlips)
            outFlips[total] = line[i];
          total++;
        }
        break;
      } else {
        break;
      }
      r += DIR_DR[d];
      c += DIR_DC[d];
    }
  }
  return total;
}

u8 reversi_count_legal(const u8 *b, u8 player, u8 *outMoves) {
  u8 pos, cnt = 0;
  for (pos = 0; pos < BOARD_SIZE; pos++) {
    if (b[pos] == CELL_EMPTY && reversi_get_flips(b, pos, player, NULL) > 0) {
      if (outMoves)
        outMoves[cnt] = pos;
      cnt++;
    }
  }
  return cnt;
}

static bool has_empty_cells(void) {
  u8 i;
  for (i = 0; i < BOARD_SIZE; i++) {
    if (gGame.board[i] == CELL_EMPTY)
      return TRUE;
  }
  return FALSE;
}

static const char *move_reason(u8 pos, bool *danger, bool explain) {
  static const u8 corners[] = {0, 7, 56, 63};
  u8 next[BOARD_SIZE], flips[MAX_FLIPS], i;
  u8 player = gGame.currentPlayer, opp = opponent_of(player);
  u8 count = reversi_get_flips(gGame.board, pos, player, flips);
  for (i = 0; i < BOARD_SIZE; i++)
    next[i] = gGame.board[i];
  next[pos] = player;
  for (i = 0; i < count; i++)
    next[flips[i]] = player;
  *danger = FALSE;
  for (i = 0; i < 4; i++)
    if (reversi_get_flips(next, corners[i], opp, NULL))
      *danger = TRUE;
  if (!explain)
    return NULL;
  if (is_corner(pos))
    return "TAKE CORNER";
  if (*danger)
    return "CORNER RISK";
  u8 replies = reversi_count_legal(next, opp, NULL);
  if (!replies)
    return reversi_count_legal(next, player, NULL) ? "FORCE PASS" : "END GAME";
  if (replies < reversi_count_legal(gGame.board, opp, NULL))
    return "LIMIT MOVES";
  if (pos < 8 || pos >= 56 || (pos & 7) == 0 || (pos & 7) == 7)
    return "TAKE EDGE";
  return "BEST FOUND";
}

void reversi_update_preview(void) {
  u8 i;
  u8 newMask[BOARD_SIZE];
  u8 flips[MAX_FLIPS];
  u8 cnt = 0;
  bool changed = FALSE;
  u8 curPos = (u8)((gGame.cursorRow << 3) | gGame.cursorCol);

  for (i = 0; i < BOARD_SIZE; i++)
    newMask[i] = 0;

  gGame.danger = FALSE;
  if (gGame.screen == SMODE_PLAYING && reversi_is_human_turn() &&
      !gGame.animatingFlips && curPos < BOARD_SIZE && gGame.legalMask[curPos]) {
    if (saveData.hintsEnabled)
      move_reason(curPos, &gGame.danger, FALSE);
    cnt = reversi_get_flips(gGame.board, curPos, gGame.currentPlayer, flips);
    for (i = 0; i < cnt; i++) {
      newMask[flips[i]] = 1;
    }
  }

  for (i = 0; i < BOARD_SIZE; i++) {
    if (gGame.previewMask[i] != newMask[i]) {
      gGame.previewMask[i] = newMask[i];
      changed = TRUE;
    }
  }
  if (changed)
    gGame.boardDirty = TRUE;
}

static void refresh_counts_and_legal(void) {
  u8 i;
  u16 cb = 0, cw = 0;
  u8 lc = 0;
  for (i = 0; i < BOARD_SIZE; i++) {
    u8 bonus = (gGame.gameMode == GMODE_ARCADE && gGame.bonusMask[i]) ? 2 : 1;
    if (gGame.board[i] == CELL_BLACK)
      cb += bonus;
    else if (gGame.board[i] == CELL_WHITE)
      cw += bonus;
    gGame.legalMask[i] = 0;
    if (gGame.board[i] == CELL_EMPTY &&
        reversi_get_flips(gGame.board, i, gGame.currentPlayer, NULL) > 0) {
      gGame.legalMask[i] = 1;
      lc++;
    }
  }
  gGame.countBlack = cb;
  gGame.countWhite = cw;
  gGame.legalCount = lc;
  gGame.boardDirty = TRUE;
  reversi_update_preview();
}

static void set_status(StatusMsg msg, u8 frames) {
  gGame.status = msg;
  gGame.statusFrames = frames;
}

static void finish_game(bool timeExpired, u8 loserColor) {
  u8 winner = CELL_EMPTY;

  gGame.screen = SMODE_GAMEOVER;
  if (gGame.resumedSlot < NUM_SUSPEND_SLOTS) {
    save_suspend_clear_slot(gGame.resumedSlot);
    gGame.resumedSlot = NUM_SUSPEND_SLOTS;
  }
  audio_set_bgm(BGM_NONE);

  if (gGame.gameMode == GMODE_PUZZLE) {
    if (gPuzzles[gGame.puzzleIndex].goalType == PGOAL_WIN &&
        (!has_empty_cells() ||
         (gGame.legalCount == 0 &&
          reversi_count_legal(gGame.board, opponent_of(gGame.currentPlayer),
                              NULL) == 0))) {
      gGame.puzzleSolved = (gGame.countBlack > gGame.countWhite);
    }
    if (gGame.challenge == RUSH) {
      bool solved = gGame.puzzleSolved;
      if (solved) {
        gGame.stage++;
        if (!timeExpired)
          gGame.puzzleIndex = (gGame.puzzleIndex + 1) % NUM_PUZZLES;
      }
      if (timeExpired) {
        gGame.winner = CELL_EMPTY;
        gGame.puzzleSolved = FALSE;
        gGame.winCelebFrames = 0;
        set_status(STATUS_TIME_OVER, 255);
        return;
      }
      reversi_start_match();
      set_status(solved ? STATUS_PUZ_SOLVED : STATUS_PUZ_FAIL, 40);
      return;
    }
    if (gGame.puzzleSolved) {
      gGame.winner = CELL_BLACK;
      gGame.winCelebFrames = 45;
      saveData.puzzlesClearedMask |= (u16)(1U << gGame.puzzleIndex);
      save_store();
      set_status(STATUS_PUZ_SOLVED, 255);
      audio_play_sfx(SFX_WIN, 0);
    } else {
      gGame.winner = CELL_WHITE;
      gGame.winCelebFrames = 0;
      set_status(STATUS_PUZ_FAIL, 255);
      audio_play_sfx(SFX_LOSE, 0);
    }
    return;
  }

  if (timeExpired) {
    winner = opponent_of(loserColor);
    set_status(STATUS_TIME_OVER, 255);
  } else if (gGame.countBlack > gGame.countWhite) {
    winner = CELL_BLACK;
    set_status(STATUS_BLACK_WIN, 255);
  } else if (gGame.countWhite > gGame.countBlack) {
    winner = CELL_WHITE;
    set_status(STATUS_WHITE_WIN, 255);
  } else {
    set_status(STATUS_DRAW, 255);
  }
  gGame.winner = winner;

  if (gGame.gameMode == GMODE_2P || gGame.gameMode == GMODE_DEMO ||
      winner == CELL_EMPTY || winner == gGame.humanColor) {
    gGame.winCelebFrames = IS_PAL_SYSTEM ? 38 : 45;
  } else {
    gGame.winCelebFrames = 0;
  }

  if (gGame.challenge == CAMPAIGN && winner == gGame.humanColor &&
      gGame.stage < 4) {
    gGame.chapter = gGame.stage + 1;
    saveData.unlockedRivalsMask |= (1U << gGame.chapter);
    save_store();
  }
  if (gGame.challenge != STANDARD) {
    audio_play_sfx(winner == gGame.humanColor ? SFX_WIN : SFX_LOSE, 0);
    return;
  }
  if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_TOURNEY ||
      gGame.gameMode == GMODE_ARCADE) {
    u8 effLvl = reversi_active_ai_level();
    u8 idx = (u8)(effLvl - 1);
    s8 outcome = 0;
    if (idx < AI_LEVELS) {
      if (winner == CELL_EMPTY) {
        saveData.draws[idx]++;
        outcome = 0;
        audio_play_sfx(SFX_WIN, 0);
      } else if (winner == gGame.humanColor) {
        saveData.wins[idx]++;
        outcome = 1;
        if (gGame.gameMode == GMODE_TOURNEY && gGame.tourneyStage == 3) {
          saveData.tourneyCleared = 1;
        }
        audio_play_sfx(SFX_WIN, 0);
      } else {
        saveData.losses[idx]++;
        outcome = -1;
        audio_play_sfx(SFX_LOSE, 0);
      }
      save_record_match(effLvl, outcome);
    }
  } else {
    audio_play_sfx(SFX_WIN, 0);
  }
}

static void push_undo_snapshot(void) {
  u8 i;
  UndoSnapshot *s = &gGame.undoStack[gGame.undoHead];
  for (i = 0; i < BOARD_SIZE; i++)
    s->board[i] = gGame.board[i];
  s->currentPlayer = gGame.currentPlayer;
  s->lastMove = gGame.lastMove;
  s->timeFrames[CELL_BLACK] = gGame.timeFrames[CELL_BLACK];
  s->timeFrames[CELL_WHITE] = gGame.timeFrames[CELL_WHITE];
  s->skillUsed = gGame.skillUsed;
  s->chargesLeft = gGame.chargesLeft;
  s->shieldPos = gGame.shieldPos;
  s->shieldOwner = gGame.shieldOwner;
  s->skillCount = skills.count;
  s->historyLen = gGame.historyLen;
  s->bestFlipMove = gGame.bestFlipMove;
  s->bestFlipCount = gGame.bestFlipCount;
  s->valid = TRUE;

  gGame.undoHead = (u8)((gGame.undoHead + 1) % UNDO_STACK_SIZE);
  if (gGame.undoCount < UNDO_STACK_SIZE)
    gGame.undoCount++;
}

static bool check_puzzle_goal(u8 pos, u8 flipCnt) {
  const PuzzleDef *pz = &gPuzzles[gGame.puzzleIndex];
  if (pz->goalType == PGOAL_CORNER)
    return is_corner(pos);
  if (pz->goalType == PGOAL_SWING5)
    return (flipCnt >= 5);
  if (pz->goalType == PGOAL_SWING6)
    return (flipCnt >= 6);
  if (pz->goalType == PGOAL_WIN) {
    return (gGame.countBlack + gGame.countWhite == BOARD_SIZE &&
            gGame.countBlack > gGame.countWhite);
  }
  return FALSE;
}

static void apply_move_internal(u8 pos, u8 player) {
  u8 flipList[MAX_FLIPS];
  u8 flipCnt;
  u8 i;

  if (gGame.gameMode != GMODE_DEMO && gGame.gameMode != GMODE_PUZZLE) {
    if (gGame.gameMode == GMODE_2P || player == gGame.humanColor) {
      push_undo_snapshot();
    }
  }

  flipCnt = reversi_get_flips(gGame.board, pos, player, flipList);
  gGame.board[pos] = player;
  gGame.lastMove = pos;
  gGame.coachPos = 255;
  gGame.consecutivePasses = 0;
  gGame.lastFlipCount = flipCnt;

  if (gGame.historyLen < BOARD_SIZE) {
    gGame.historyPos[gGame.historyLen] = pos;
    gGame.historyPlayer[gGame.historyLen] = player;
    gGame.historyLen++;
  }

  gGame.placeAnim.active = TRUE;
  gGame.placeAnim.pos = pos;
  gGame.placeAnim.color = player;
  gGame.placeAnim.step = 0;

  for (i = 0; i < MAX_FLIPS; i++)
    gGame.flips[i].active = FALSE;
  gGame.animatingFlips = (flipCnt > 0);
  for (i = 0; i < flipCnt; i++) {
    u8 fp = flipList[i];
    gGame.board[fp] = player;
    gGame.flips[i].active = TRUE;
    gGame.flips[i].pos = fp;
    gGame.flips[i].fromColor = opponent_of(player);
    gGame.flips[i].toColor = player;
    s16 dx = (fp & 7) - (pos & 7), dy = (fp >> 3) - (pos >> 3);
    if (dx < 0)
      dx = -dx;
    if (dy < 0)
      dy = -dy;
    gGame.flips[i].delay =
        saveData.fastFlips
            ? 1
            : (u8)((dx > dy ? dx : dy) * 3 +
                   (player != gGame.humanColor && gGame.gameMode != GMODE_2P
                        ? 6
                        : 0));
    gGame.flips[i].tick = 0;
    gGame.flips[i].frame = (gGame.flips[i].fromColor == CELL_BLACK) ? 0 : 12;
  }

  if (is_corner(pos)) {
    spawn_fx(pos, FX_BURST);
    set_status(STATUS_CORNER, 55);
    audio_play_sfx(SFX_CORNER, 0);
    if (player == gGame.humanColor) {
      gGame.rivalMood = MOOD_SHOCK;
      gGame.rivalMoodFrames = 90;
    } else {
      gGame.rivalMood = MOOD_SMUG;
      gGame.rivalMoodFrames = 90;
    }
  } else if (gGame.gameMode == GMODE_ARCADE && gGame.bonusMask[pos]) {
    spawn_fx(pos, FX_BURST);
    set_status(STATUS_BONUS_2X, 55);
    audio_play_sfx(SFX_CORNER, 0);
  } else if (flipCnt >= 4) {
    spawn_fx(pos, FX_CRIT);
    set_status(STATUS_NICE_FLIP, 55);
    audio_play_sfx(SFX_PLACE, 0);
    if (player == gGame.humanColor) {
      gGame.rivalMood = MOOD_SHOCK;
      gGame.rivalMoodFrames = 75;
    }
  } else {
    audio_play_sfx(SFX_PLACE, 0);
  }
  if (flipCnt >= 5) {
    gGame.shakeFrames = 8;
    spawn_fx(flipList[flipCnt - 1], FX_BURST);
    if (flipCnt >= 8)
      spawn_fx(flipList[0], FX_CRIT);
  }

  if (flipCnt > gGame.bestFlipCount) {
    gGame.bestFlipCount = flipCnt;
    gGame.bestFlipMove = gGame.historyLen;
  }

  if (gGame.challenge == BOSS && player != gGame.humanColor &&
      !gGame.bossUsed && gGame.historyLen >= 10) {
    record_skill(pos, CELL_BLOCKED);
    gGame.shieldPos = pos;
    gGame.shieldOwner = player;
    gGame.bossUsed = TRUE;
    spawn_fx(pos, FX_BURST);
    set_status(STATUS_SHIELDED, 60);
  }
  gGame.currentPlayer = opponent_of(player);
  if (gGame.shieldPos < BOARD_SIZE &&
      gGame.shieldOwner == gGame.currentPlayer) {
    gGame.shieldPos = 255;
  }
  refresh_counts_and_legal();

  if (gGame.historyLen > 0 && gGame.historyLen <= BOARD_SIZE) {
    s16 diff = (s16)gGame.countBlack - (s16)gGame.countWhite;
    if (diff > 64)
      diff = 64;
    if (diff < -64)
      diff = -64;
    gGame.scoreDiffHist[gGame.historyLen - 1] = (s8)diff;
  }

  gGame.slowFinish = !saveData.fastFlips && !gGame.legalCount &&
                     gGame.countBlack != gGame.countWhite;
  /* Puzzle evaluation */
  if (gGame.gameMode == GMODE_PUZZLE) {
    if (player == CELL_BLACK) {
      if (gGame.puzzleMovesLeft > 0)
        gGame.puzzleMovesLeft--;
      if (check_puzzle_goal(pos, flipCnt)) {
        gGame.puzzleSolved = TRUE;
        if (!gGame.animatingFlips)
          finish_game(FALSE, 0);
        return;
      }
      if (gGame.puzzleMovesLeft == 0 && !gGame.puzzleSolved) {
        if (!gGame.animatingFlips)
          finish_game(FALSE, 0);
        return;
      }
    }
  }

  if (!has_empty_cells()) {
    if (!gGame.animatingFlips)
      finish_game(FALSE, 0);
    return;
  }

  if (gGame.legalCount == 0) {
    gGame.consecutivePasses++;
    gGame.currentPlayer = opponent_of(gGame.currentPlayer);
    if (gGame.shieldOwner == gGame.currentPlayer)
      gGame.shieldPos = 255;
    refresh_counts_and_legal();
    if (gGame.legalCount == 0) {
      if (!gGame.animatingFlips)
        finish_game(FALSE, 0);
      return;
    }
    gGame.slowFinish = FALSE;
    set_status(STATUS_PASS, 55);
    audio_play_sfx(SFX_PASS, 0);
  }

  if (!reversi_is_human_turn()) {
    gGame.aiThinkFrames = gGame.consecutivePasses ? 55
                          : (gGame.gameMode == GMODE_DEMO)
                              ? (IS_PAL_SYSTEM ? 17 : 20)
                              : (IS_PAL_SYSTEM ? 15 : 18);
    if (gGame.rivalMoodFrames == 0)
      gGame.rivalMood = MOOD_THINK;
  } else if (gGame.rivalMoodFrames == 0) {
    s16 lead = (gGame.humanColor == CELL_BLACK)
                   ? ((s16)gGame.countWhite - (s16)gGame.countBlack)
                   : ((s16)gGame.countBlack - (s16)gGame.countWhite);
    gGame.rivalMood = (lead >= 6) ? MOOD_SMUG : MOOD_IDLE;
  }
}

static void apply_silent_move(u8 pos, u8 player) {
  u8 flips[MAX_FLIPS];
  u8 cnt = reversi_get_flips(gGame.board, pos, player, flips);
  u8 i;
  if (cnt == 0)
    return;
  gGame.board[pos] = player;
  for (i = 0; i < cnt; i++)
    gGame.board[flips[i]] = player;
}

static void clear_animations(void) {
  u8 i;
  gGame.shakeFrames = 0;
  gGame.winCelebFrames = 0;
  gGame.animatingFlips = FALSE;
  gGame.placeAnim.active = FALSE;
  for (i = 0; i < MAX_FLIPS; i++)
    gGame.flips[i].active = FALSE;
  for (i = 0; i < MAX_FX; i++)
    gGame.fx[i].active = FALSE;
}

void reversi_start_match(void) {
  u8 i;
  u32 tf =
      (gGame.gameMode == GMODE_PUZZLE) ? 0 : initial_time_frames(gGame.timeOpt);

  if (gGame.challenge == BLITZ)
    tf = 60UL * reversi_fps();
  if (gGame.challenge == SURVIVAL || gGame.challenge == CAMPAIGN) {
    gGame.aiLevel = (gGame.stage < 4 ? gGame.stage : 4) + 1;
    gGame.humanColor = CELL_BLACK;
  }
  if (gGame.challenge == BOSS) {
    gGame.aiLevel = 5;
    gGame.humanColor = CELL_BLACK;
  }
  gGame.resumedSlot = NUM_SUSPEND_SLOTS;
  skills.count = 0;
  gGame.bossUsed = FALSE;
  gGame.chargesLeft = gGame.challenge == CUSTOM ? gGame.charges : 1;
  for (i = 0; i < BOARD_SIZE; i++) {
    gGame.board[i] = CELL_EMPTY;
    gGame.bonusMask[i] = 0;
    gGame.previewMask[i] = 0;
    gGame.scoreDiffHist[i] = 0;
  }

  if (gGame.gameMode == GMODE_PUZZLE) {
    puzzles_unpack(gGame.puzzleIndex, gGame.board);
    gGame.humanColor = CELL_BLACK;
    gGame.currentPlayer = CELL_BLACK;
    gGame.puzzleMovesLeft = gPuzzles[gGame.puzzleIndex].maxMoves;
    gGame.puzzleSolved = FALSE;
  } else {
    gGame.board[27] = CELL_WHITE;
    gGame.board[28] = CELL_BLACK;
    gGame.board[35] = CELL_BLACK;
    gGame.board[36] = CELL_WHITE;
    gGame.currentPlayer = CELL_BLACK;

    if (gGame.gameMode == GMODE_TOURNEY) {
      gGame.humanColor = CELL_BLACK;
      gGame.aiLevel = (u8)(gGame.tourneyStage + 1);
    } else if (gGame.gameMode == GMODE_ARCADE) {
      u8 p = (u8)(gGame.rngSeed % 3);
      u8 blocks = gGame.challenge == CUSTOM ? gGame.blocks : 4;
      for (i = 0; i < blocks; i++)
        gGame.board[ARCADE_PRESETS[p][i]] = CELL_BLOCKED;
      set_arcade_bonus(p);
    } else if (gGame.challenge == CAMPAIGN && gGame.stage >= 2) {
      gGame.board[0] = CELL_WHITE;
      if (gGame.stage >= 3)
        gGame.board[63] = CELL_WHITE;
    } else if (gGame.startOpt == START_XOT) {
      u8 idx = (u8)(gGame.rngSeed & 7);
      for (i = 0; i < 4; i++) {
        apply_silent_move(XOT_OPENINGS[idx][i], gGame.currentPlayer);
        gGame.currentPlayer = opponent_of(gGame.currentPlayer);
      }
    } else if (gGame.startOpt == START_HANDICAP) {
      gGame.board[0] = CELL_BLACK;
      gGame.board[63] = CELL_BLACK;
    }
  }

  for (i = 0; i < BOARD_SIZE; i++)
    gGame.startBoard[i] = gGame.board[i];
  gGame.historyLen = 0;
  gGame.replayIndex = 0;
  gGame.replayAuto = FALSE;
  gGame.bestFlipCount = 0;
  gGame.bestFlipMove = 0;

  gGame.lastMove = 255;
  gGame.coachPos = 255;
  gGame.shieldPos = 255;
  gGame.shieldOwner = CELL_EMPTY;
  gGame.skillUsed = FALSE;
  gGame.cursorRow = 2;
  gGame.cursorCol = 3;

  gGame.timeFrames[CELL_BLACK] = tf;
  gGame.timeFrames[CELL_WHITE] = tf;
  gGame.hurryPlayed[CELL_BLACK] = FALSE;
  gGame.hurryPlayed[CELL_WHITE] = FALSE;

  gGame.consecutivePasses = 0;
  gGame.aiThinkFrames =
      (!reversi_is_human_turn()) ? (IS_PAL_SYSTEM ? 18 : 22) : 0;
  gGame.status = STATUS_YOUR_TURN;
  gGame.statusFrames = 0;
  gGame.lastFlipCount = 0;
  gGame.winner = CELL_EMPTY;
  gGame.rivalMood = MOOD_IDLE;
  gGame.rivalMoodFrames = 0;
  clear_animations();
  for (i = 0; i < UNDO_STACK_SIZE; i++)
    gGame.undoStack[i].valid = FALSE;
  gGame.undoCount = 0;
  gGame.undoHead = 0;

  if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_TOURNEY ||
      gGame.gameMode == GMODE_ARCADE) {
    gGame.screen = SMODE_VS;
    gGame.vsFrames = IS_PAL_SYSTEM ? 175 : 210;
  } else {
    gGame.screen = SMODE_PLAYING;
    gGame.vsFrames = 0;
  }
  refresh_counts_and_legal();
  sync_bgm();
  audio_play_sfx(SFX_MENU, 0);
}

void reversi_begin_from_vs(void) {
  if (gGame.screen != SMODE_VS)
    return;
  gGame.screen = SMODE_PLAYING;
  gGame.vsFrames = 0;
  refresh_counts_and_legal();
  sync_bgm();
}

bool reversi_use_skill(void) {
  u8 curPos = (u8)((gGame.cursorRow << 3) | gGame.cursorCol);
  u8 opp = opponent_of(gGame.humanColor);
  if (gGame.screen != SMODE_PLAYING || gGame.gameMode != GMODE_ARCADE ||
      !reversi_is_human_turn() || gGame.animatingFlips) {
    return FALSE;
  }
  if (gGame.skillUsed || !gGame.chargesLeft) {
    set_status(STATUS_NO_SKILL, 45);
    audio_play_sfx(SFX_INVALID, 0);
    return FALSE;
  }
  if (gGame.arcadeSkill == SKILL_SHIELD) {
    u8 target =
        (gGame.board[curPos] == gGame.humanColor) ? curPos : gGame.lastMove;
    if (target >= BOARD_SIZE || gGame.board[target] != gGame.humanColor) {
      set_status(STATUS_INVALID, 35);
      audio_play_sfx(SFX_INVALID, 0);
      return FALSE;
    }
    if (gGame.shieldPos < BOARD_SIZE) {
      set_status(STATUS_SHIELDED, 40);
      return FALSE;
    }
    record_skill(target, CELL_BLOCKED);
    gGame.shieldPos = target;
    gGame.shieldOwner = gGame.humanColor;
    gGame.skillUsed = (--gGame.chargesLeft == 0);
    spawn_fx(target, FX_BURST);
    set_status(STATUS_SHIELDED, 60);
    audio_play_sfx(SFX_CORNER, 0);
    gGame.boardDirty = TRUE;
    return TRUE;
  } else if (gGame.arcadeSkill == SKILL_SWAP) {
    if (curPos >= BOARD_SIZE || curPos == gGame.shieldPos ||
        gGame.board[curPos] != opp || is_corner(curPos)) {
      set_status(STATUS_INVALID, 35);
      audio_play_sfx(SFX_INVALID, 0);
      return FALSE;
    }
    record_skill(curPos, gGame.humanColor);
    gGame.board[curPos] = gGame.humanColor;
    gGame.skillUsed = (--gGame.chargesLeft == 0);
    spawn_fx(curPos, FX_CRIT);
    set_status(STATUS_SWAPPED, 60);
    gGame.rivalMood = MOOD_SHOCK;
    gGame.rivalMoodFrames = 75;
    audio_play_sfx(SFX_CORNER, 0);
    refresh_counts_and_legal();
    if (gGame.legalCount == 0) {
      gGame.consecutivePasses++;
      gGame.currentPlayer = opponent_of(gGame.currentPlayer);
      refresh_counts_and_legal();
      if (gGame.legalCount == 0) {
        finish_game(FALSE, 0);
      } else {
        set_status(STATUS_PASS, 55);
        audio_play_sfx(SFX_PASS, 0);
        if (!reversi_is_human_turn())
          gGame.aiThinkFrames = 18;
      }
    }
    return TRUE;
  } else {
    if (curPos >= BOARD_SIZE || gGame.board[curPos] != CELL_BLOCKED) {
      set_status(STATUS_INVALID, 35);
      audio_play_sfx(SFX_INVALID, 0);
      return FALSE;
    }
    record_skill(curPos, CELL_EMPTY);
    gGame.board[curPos] = CELL_EMPTY;
    gGame.skillUsed = (--gGame.chargesLeft == 0);
    spawn_fx(curPos, FX_CRIT);
    set_status(STATUS_SMASHED, 60);
    audio_play_sfx(SFX_PLACE, 0);
    refresh_counts_and_legal();
    return TRUE;
  }
}

bool reversi_is_human_turn(void) {
  if (gGame.gameMode == GMODE_2P)
    return TRUE;
  if (gGame.gameMode == GMODE_DEMO)
    return FALSE;
  if (gGame.gameMode == GMODE_PUZZLE)
    return (gGame.currentPlayer == CELL_BLACK);
  return gGame.currentPlayer == gGame.humanColor;
}

bool reversi_try_human_move(u8 pos) {
  if (gGame.screen != SMODE_PLAYING || gGame.animatingFlips ||
      !reversi_is_human_turn())
    return FALSE;
  if (pos >= BOARD_SIZE || !gGame.legalMask[pos]) {
    set_status(STATUS_INVALID, 35);
    audio_play_sfx(SFX_INVALID, 0);
    return FALSE;
  }
  apply_move_internal(pos, gGame.currentPlayer);
  return TRUE;
}

bool reversi_undo_locked(void) {
  return gGame.challenge == BOSS || gGame.challenge == BLITZ ||
         gGame.challenge == SURVIVAL;
}

bool reversi_undo(void) {
  u8 i;
  UndoSnapshot *s;
  if (gGame.screen != SMODE_PLAYING && gGame.screen != SMODE_PAUSED)
    return FALSE;
  if (reversi_undo_locked() || gGame.gameMode == GMODE_DEMO ||
      gGame.gameMode == GMODE_PUZZLE || gGame.undoCount == 0 ||
      gGame.animatingFlips) {
    set_status(STATUS_NO_UNDO, 45);
    audio_play_sfx(SFX_INVALID, 0);
    return FALSE;
  }

  gGame.undoHead =
      (u8)((gGame.undoHead + UNDO_STACK_SIZE - 1) % UNDO_STACK_SIZE);
  gGame.undoCount--;
  s = &gGame.undoStack[gGame.undoHead];

  for (i = 0; i < BOARD_SIZE; i++)
    gGame.board[i] = s->board[i];
  gGame.currentPlayer = s->currentPlayer;
  gGame.lastMove = s->lastMove;
  gGame.timeFrames[CELL_BLACK] = s->timeFrames[CELL_BLACK];
  gGame.timeFrames[CELL_WHITE] = s->timeFrames[CELL_WHITE];
  gGame.skillUsed = s->skillUsed;
  gGame.chargesLeft = s->chargesLeft;
  gGame.shieldPos = s->shieldPos;
  gGame.shieldOwner = s->shieldOwner;
  s->valid = FALSE;

  gGame.aiThinkFrames = 0;
  gGame.placeAnim.active = FALSE;
  gGame.coachPos = 255;
  skills.count = s->skillCount;
  gGame.historyLen = s->historyLen;
  gGame.bestFlipMove = s->bestFlipMove;
  gGame.bestFlipCount = s->bestFlipCount;
  refresh_counts_and_legal();
  set_status(STATUS_UNDO_OK, 45);
  audio_play_sfx(SFX_UNDO, 0);
  return TRUE;
}

void reversi_request_coach(void) {
  u8 suggestion;
  if (gGame.screen != SMODE_PLAYING || !reversi_is_human_turn() ||
      gGame.animatingFlips)
    return;
  if (gGame.coachPos < BOARD_SIZE) {
    /* Second press snaps cursor directly to suggested square */
    gGame.cursorRow = (u8)(gGame.coachPos >> 3);
    gGame.cursorCol = (u8)(gGame.coachPos & 7);
    reversi_update_preview();
    audio_play_sfx(SFX_CURSOR, 0);
    return;
  }
  if (gGame.gameMode == GMODE_PUZZLE &&
      gPuzzles[gGame.puzzleIndex].goalType != PGOAL_WIN) {
    for (suggestion = 0; suggestion < BOARD_SIZE; suggestion++) {
      if (gGame.legalMask[suggestion] &&
          check_puzzle_goal(
              suggestion,
              reversi_get_flips(gGame.board, suggestion, CELL_BLACK, NULL)))
        break;
    }
  } else
    suggestion =
        ai_choose_move(gGame.board, gGame.currentPlayer,
                       gGame.gameMode == GMODE_PUZZLE ? 5 : 3, gGame.historyPos,
                       gGame.historyLen, &gGame.rngSeed);
  if (suggestion < BOARD_SIZE) {
    bool danger;
    gGame.coachReason = move_reason(suggestion, &danger, TRUE);
    gGame.coachPos = suggestion;
    spawn_fx(suggestion, FX_BURST);
    set_status(STATUS_COACH, 60);
    audio_play_sfx(SFX_COACH, 0);
  }
}

void reversi_start_replay(void) {
  if (gGame.historyLen == 0)
    return;
  gGame.resumedSlot = NUM_SUSPEND_SLOTS;
  clear_animations();
  gGame.screen = SMODE_REPLAY;
  gGame.replayIndex = 0;
  gGame.replayAuto = TRUE;
  gGame.replayTick = 0;
  gGame.replayAnalysisValid = FALSE;
  gGame.replayBestMove = 255;
  gGame.replayEvalSwing = 0;
  reversi_replay_step(0);
}

void reversi_replay_step(s8 delta) {
  u8 i;
  s16 next = (s16)gGame.replayIndex + delta;
  if (next < 0)
    next = 0;
  if (next > (s16)gGame.historyLen)
    next = (s16)gGame.historyLen;
  gGame.replayIndex = (u8)next;
  gGame.replayAnalysisValid = FALSE;
  gGame.replayBestMove = 255;
  gGame.replayEvalSwing = 0;

  for (i = 0; i < BOARD_SIZE; i++)
    gGame.board[i] = gGame.startBoard[i];
  gGame.lastMove = 255;
  gGame.shieldPos = 255;
  gGame.shieldOwner = CELL_EMPTY;
  u8 event = 0;
  for (i = 0; i <= gGame.replayIndex; i++) {
    while (event < skills.count && skills.events[event].ply == i) {
      const SkillEvent *e = &skills.events[event++];
      // Shield protects the existing disc. Swap and Smash replace a cell.
      if (e->effect == CELL_BLOCKED) {
        gGame.shieldPos = e->pos;
        gGame.shieldOwner = gGame.board[e->pos];
      } else
        gGame.board[e->pos] = e->effect;
    }
    if (i == gGame.replayIndex)
      break;
    u8 player = gGame.historyPlayer[i];
    apply_silent_move(gGame.historyPos[i], player);
    gGame.lastMove = gGame.historyPos[i];
    if (player != gGame.shieldOwner ||
        (i + 1 < gGame.historyLen && gGame.historyPlayer[i + 1] == player))
      gGame.shieldPos = 255;
  }
  gGame.currentPlayer = (gGame.replayIndex < gGame.historyLen)
                            ? gGame.historyPlayer[gGame.replayIndex]
                            : CELL_BLACK;
  refresh_counts_and_legal();
}

bool reversi_analyze_replay_move(void) {
  s16 playedSc = 0;
  s16 bestSc = 0;
  u8 best;
  if (gGame.screen != SMODE_REPLAY || gGame.replayIndex >= gGame.historyLen)
    return FALSE;
  best = ai_analyze_position(
      gGame.board, gGame.historyPlayer[gGame.replayIndex],
      gGame.historyPos[gGame.replayIndex], &playedSc, &bestSc);
  if (best >= BOARD_SIZE)
    return FALSE;
  gGame.replayBestMove = best;
  gGame.replayEvalSwing = (s16)(bestSc - playedSc);
  gGame.replayAnalysisValid = TRUE;
  gGame.replayAuto = FALSE;
  spawn_fx(best, FX_BURST);
  audio_play_sfx(SFX_COACH, 0);
  return TRUE;
}

void reversi_retry(void) {
  if (gGame.screen != SMODE_REPLAY || !gGame.replayAnalysisValid)
    return;
  if (!gGame.legalCount)
    return;
  for (u8 i = 0; i < BOARD_SIZE; i++)
    gGame.scoreDiffHist[i] = 0;
  gGame.challenge = PRACTICE;
  gGame.gameMode = GMODE_1P;
  gGame.humanColor = gGame.currentPlayer;
  gGame.timeOpt = TIME_NONE;
  gGame.historyLen = gGame.replayIndex;
  while (skills.count && skills.events[skills.count - 1].ply > gGame.historyLen)
    skills.count--;
  gGame.winner = CELL_EMPTY;
  gGame.cursorRow = gGame.replayBestMove >> 3;
  gGame.cursorCol = gGame.replayBestMove & 7;
  gGame.undoHead = gGame.undoCount = 0;
  gGame.bestFlipCount = gGame.bestFlipMove = 0;
  gGame.screen = SMODE_PLAYING;
  gGame.coachPos = 255;
  gGame.statusFrames = 0;
  gGame.replayAnalysisValid = FALSE;
  refresh_counts_and_legal();
  sync_bgm();
}

static SuspendData suspBuf;
static ReplayBookmark rplBuf;

bool reversi_suspend_match(void) {
  u8 i;
  u8 slot;
  if (gGame.challenge != STANDARD || gGame.animatingFlips ||
      gGame.gameMode > GMODE_2P)
    return FALSE;

  suspBuf.skills = skills;
  suspBuf.gameMode = (u8)gGame.gameMode;
  suspBuf.aiLevel = gGame.aiLevel;
  suspBuf.tourneyStage = gGame.tourneyStage;
  suspBuf.puzzleIndex = gGame.puzzleIndex;
  suspBuf.puzzleMovesLeft = gGame.puzzleMovesLeft;
  suspBuf.humanColor = gGame.humanColor;
  suspBuf.startOpt = (u8)gGame.startOpt;
  suspBuf.timeOpt = (u8)gGame.timeOpt;
  suspBuf.currentPlayer = gGame.currentPlayer;
  suspBuf.lastMove = gGame.lastMove;
  suspBuf.cursorRow = gGame.cursorRow;
  suspBuf.cursorCol = gGame.cursorCol;
  suspBuf.shieldPos = gGame.shieldPos;
  suspBuf.shieldOwner = gGame.shieldOwner;
  suspBuf.arcadeSkill = (u8)gGame.arcadeSkill;
  suspBuf.skillUsed = gGame.skillUsed ? 1 : 0;
  suspBuf.consecutivePasses = gGame.consecutivePasses;
  suspBuf.bestFlipCount = gGame.bestFlipCount;
  suspBuf.bestFlipMove = gGame.bestFlipMove;
  suspBuf.historyLen = gGame.historyLen;
  suspBuf.timeBlack = gGame.timeFrames[CELL_BLACK];
  suspBuf.timeWhite = gGame.timeFrames[CELL_WHITE];
  for (i = 0; i < BOARD_SIZE; i++) {
    suspBuf.board[i] = gGame.board[i];
    suspBuf.startBoard[i] = gGame.startBoard[i];
    suspBuf.bonusMask[i] = gGame.bonusMask[i];
    suspBuf.historyPos[i] = gGame.historyPos[i];
    suspBuf.historyPlayer[i] = gGame.historyPlayer[i];
    suspBuf.scoreDiffHist[i] = gGame.scoreDiffHist[i];
  }

  slot = save_default_suspend_slot((u8)gGame.gameMode);
  save_suspend_store_slot(slot, &suspBuf);
  gGame.gameMode = GMODE_CONTINUE;
  gGame.screen = SMODE_TITLE;
  audio_set_bgm(BGM_TITLE);
  audio_play_sfx(SFX_MENU, 0);
  return TRUE;
}

bool reversi_resume_match_slot(u8 slot) {
  u8 i;
  if (!save_suspend_load_slot(slot, &suspBuf))
    return FALSE;

  skills = suspBuf.skills;
  gGame.resumedSlot = slot;
  gGame.gameMode = (GameMode)suspBuf.gameMode;
  gGame.aiLevel = suspBuf.aiLevel;
  gGame.tourneyStage = suspBuf.tourneyStage;
  gGame.puzzleIndex = suspBuf.puzzleIndex;
  gGame.puzzleMovesLeft = suspBuf.puzzleMovesLeft;
  gGame.puzzleSolved = FALSE;
  gGame.humanColor = suspBuf.humanColor;
  gGame.startOpt = (StartOption)suspBuf.startOpt;
  gGame.timeOpt = (TimeOption)suspBuf.timeOpt;
  gGame.currentPlayer = suspBuf.currentPlayer;
  gGame.lastMove = suspBuf.lastMove;
  gGame.cursorRow = suspBuf.cursorRow;
  gGame.cursorCol = suspBuf.cursorCol;
  gGame.shieldPos = suspBuf.shieldPos;
  gGame.shieldOwner = suspBuf.shieldOwner;
  gGame.arcadeSkill = (ArcadeSkill)suspBuf.arcadeSkill;
  gGame.skillUsed = (suspBuf.skillUsed != 0);
  gGame.chargesLeft = gGame.skillUsed ? 0 : 1;
  gGame.consecutivePasses = suspBuf.consecutivePasses;
  gGame.bestFlipCount = suspBuf.bestFlipCount;
  gGame.bestFlipMove = suspBuf.bestFlipMove;
  gGame.historyLen = suspBuf.historyLen;
  gGame.timeFrames[CELL_BLACK] = suspBuf.timeBlack;
  gGame.timeFrames[CELL_WHITE] = suspBuf.timeWhite;
  gGame.hurryPlayed[CELL_BLACK] =
      (gGame.timeOpt != TIME_NONE &&
       suspBuf.timeBlack <= hurry_threshold_frames());
  gGame.hurryPlayed[CELL_WHITE] =
      (gGame.timeOpt != TIME_NONE &&
       suspBuf.timeWhite <= hurry_threshold_frames());
  for (i = 0; i < BOARD_SIZE; i++) {
    gGame.board[i] = suspBuf.board[i];
    gGame.startBoard[i] = suspBuf.startBoard[i];
    gGame.bonusMask[i] = suspBuf.bonusMask[i];
    gGame.historyPos[i] = suspBuf.historyPos[i];
    gGame.historyPlayer[i] = suspBuf.historyPlayer[i];
    gGame.scoreDiffHist[i] = suspBuf.scoreDiffHist[i];
    gGame.previewMask[i] = 0;
  }

  gGame.coachPos = 255;
  gGame.winner = CELL_EMPTY;
  gGame.status = reversi_is_human_turn() ? STATUS_YOUR_TURN : STATUS_CPU_THINK;
  gGame.statusFrames = 0;
  gGame.aiThinkFrames =
      (!reversi_is_human_turn()) ? (IS_PAL_SYSTEM ? 15 : 18) : 0;
  gGame.rivalMood = MOOD_IDLE;
  gGame.rivalMoodFrames = 0;
  clear_animations();
  for (i = 0; i < UNDO_STACK_SIZE; i++)
    gGame.undoStack[i].valid = FALSE;
  gGame.undoCount = 0;
  gGame.undoHead = 0;

  gGame.screen = SMODE_PLAYING;
  refresh_counts_and_legal();
  sync_bgm();
  audio_play_sfx(SFX_MENU, 0);
  return TRUE;
}

bool reversi_resume_match(void) {
  return reversi_resume_match_slot(save_suspend_active_slot());
}

bool reversi_save_replay_bookmark(u8 *outSlot) {
  u8 i;
  u8 slot;
  if (gGame.historyLen == 0)
    return FALSE;
  rplBuf.skills = skills;
  rplBuf.gameMode = (u8)gGame.gameMode;
  rplBuf.aiLevel = reversi_active_ai_level();
  rplBuf.humanColor = gGame.humanColor;
  rplBuf.winner = gGame.winner;
  rplBuf.countBlack = (u8)gGame.countBlack;
  rplBuf.countWhite = (u8)gGame.countWhite;
  rplBuf.bestFlipCount = gGame.bestFlipCount;
  rplBuf.bestFlipMove = gGame.bestFlipMove;
  rplBuf.historyLen = gGame.historyLen;
  for (i = 0; i < BOARD_SIZE; i++) {
    rplBuf.bonusMask[i] = gGame.bonusMask[i];
    rplBuf.startBoard[i] = gGame.startBoard[i];
    rplBuf.historyPos[i] = gGame.historyPos[i];
    rplBuf.historyPlayer[i] = gGame.historyPlayer[i];
    rplBuf.scoreDiffHist[i] = gGame.scoreDiffHist[i];
  }
  slot = save_replay_next_slot();
  save_replay_store_slot(slot, &rplBuf);
  if (outSlot)
    *outSlot = slot;
  audio_play_sfx(SFX_CORNER, 0);
  return TRUE;
}

bool reversi_load_replay_bookmark(u8 slot) {
  u8 i;
  if (!save_replay_load_slot(slot, &rplBuf))
    return FALSE;
  skills = rplBuf.skills;
  gGame.gameMode = (GameMode)rplBuf.gameMode;
  gGame.aiLevel = rplBuf.aiLevel;
  gGame.humanColor = rplBuf.humanColor;
  gGame.winner = rplBuf.winner;
  gGame.bestFlipCount = rplBuf.bestFlipCount;
  gGame.bestFlipMove = rplBuf.bestFlipMove;
  gGame.historyLen = rplBuf.historyLen;
  for (i = 0; i < BOARD_SIZE; i++) {
    gGame.startBoard[i] = rplBuf.startBoard[i];
    gGame.historyPos[i] = rplBuf.historyPos[i];
    gGame.historyPlayer[i] = rplBuf.historyPlayer[i];
    gGame.scoreDiffHist[i] = rplBuf.scoreDiffHist[i];
    gGame.bonusMask[i] = rplBuf.bonusMask[i];
  }
  // Original bookmarks omitted bonuses. Each preset has a unique first
  // obstacle.
  if (gGame.gameMode == GMODE_ARCADE) {
    for (u8 p = 0; p < 3; p++) {
      if (gGame.startBoard[ARCADE_PRESETS[p][0]] == CELL_BLOCKED) {
        set_arcade_bonus(p);
        break;
      }
    }
  }
  reversi_start_replay();
  audio_play_sfx(SFX_MENU, 0);
  return TRUE;
}

void reversi_step(void) {
  u8 i;
  gGame.rngSeed++;

  /* Step VFX bursts on any active screen */
  for (i = 0; i < MAX_FX; i++) {
    if (gGame.fx[i].active) {
      gGame.fx[i].tick++;
      if (gGame.fx[i].tick >= 2) {
        gGame.fx[i].tick = 0;
        gGame.fx[i].frame++;
        if (gGame.fx[i].frame >= 8)
          gGame.fx[i].active = FALSE;
      }
    }
  }

  if (gGame.shakeFrames > 0)
    gGame.shakeFrames--;
  if (gGame.rivalMoodFrames > 0) {
    gGame.rivalMoodFrames--;
    if (gGame.rivalMoodFrames == 0) {
      gGame.rivalMood = MOOD_IDLE;
    }
  }

  if (gGame.screen == SMODE_SPLASH) {
    if (gGame.splashFrames > 0)
      gGame.splashFrames--;
    if (gGame.splashFrames == 0) {
      gGame.screen = SMODE_TITLE;
      audio_set_bgm(BGM_TITLE);
    }
    return;
  }

  if (gGame.screen == SMODE_VS) {
    if (gGame.vsFrames > 0)
      gGame.vsFrames--;
    if (gGame.vsFrames == 0)
      reversi_begin_from_vs();
    return;
  }

  if (gGame.screen == SMODE_GAMEOVER) {
    if (gGame.winCelebFrames > 0) {
      gGame.winCelebFrames--;
      if ((gGame.winCelebFrames & 7) == 0) {
        u8 pos = (u8)((gGame.rngSeed ^ (gGame.winCelebFrames * 13)) & 63);
        spawn_fx(pos, FX_FIREWORK);
      }
    }
    return;
  }

  if (gGame.screen == SMODE_REPLAY) {
    if (gGame.replayAuto) {
      u8 replayStepFrames = IS_PAL_SYSTEM ? 20 : 24;
      gGame.replayTick++;
      if (gGame.replayTick >= replayStepFrames) {
        gGame.replayTick = 0;
        if (gGame.replayIndex < gGame.historyLen) {
          reversi_replay_step(1);
          audio_play_sfx(SFX_PLACE, 0);
        } else {
          gGame.replayAuto = FALSE;
        }
      }
    }
    return;
  }

  if (gGame.screen != SMODE_PLAYING)
    return;

  if ((gGame.challenge == RUSH || gGame.challenge == SURVIVAL) &&
      gGame.runFrames == 30UL * reversi_fps()) {
    set_status(STATUS_HURRY, 75);
    audio_play_sfx(SFX_HURRY, 0);
  }
  if ((gGame.challenge == RUSH || gGame.challenge == SURVIVAL) &&
      gGame.runFrames && --gGame.runFrames == 0) {
    gGame.animatingFlips = FALSE;
    gGame.placeAnim.active = FALSE;
    for (i = 0; i < MAX_FLIPS; i++)
      gGame.flips[i].active = FALSE;
    gGame.boardDirty = TRUE;
    finish_game(TRUE, gGame.humanColor);
    return;
  }
  if (gGame.statusFrames > 0 &&
      !(gGame.status == STATUS_PASS && gGame.animatingFlips)) {
    gGame.statusFrames--;
    if (gGame.statusFrames == 0) {
      gGame.status =
          reversi_is_human_turn() ? STATUS_YOUR_TURN : STATUS_CPU_THINK;
    }
  }

  if (gGame.placeAnim.active) {
    gGame.placeAnim.step++;
    if (gGame.placeAnim.step >= 4) {
      gGame.placeAnim.active = FALSE;
      gGame.boardDirty = TRUE;
    }
  }

  if (gGame.animatingFlips) {
    bool any = FALSE;
    if (gGame.slowFinish && (gGame.rngSeed & 1))
      return;
    for (i = 0; i < MAX_FLIPS; i++) {
      FlipAnim *f = &gGame.flips[i];
      if (!f->active)
        continue;
      any = TRUE;
      if (f->delay > 0) {
        f->delay--;
        if (f->delay == 0)
          audio_play_sfx(SFX_FLIP, i);
        continue;
      }
      if (saveData.fastFlips && f->frame > 0 && f->frame < 12)
        f->frame += f->toColor == CELL_WHITE ? 1 : -1;
      if (f->toColor == CELL_WHITE) {
        if (f->frame < 12)
          f->frame++;
        else {
          f->active = FALSE;
          gGame.boardDirty = TRUE;
        }
      } else {
        if (f->frame > 0)
          f->frame--;
        else {
          f->active = FALSE;
          gGame.boardDirty = TRUE;
        }
      }
    }
    if (!any) {
      gGame.animatingFlips = FALSE;
      reversi_update_preview();
      gGame.boardDirty = TRUE;
      if (gGame.gameMode == GMODE_PUZZLE &&
          (gGame.puzzleSolved || gGame.puzzleMovesLeft == 0)) {
        finish_game(FALSE, 0);
        return;
      }
      if (!has_empty_cells() || gGame.legalCount == 0) {
        finish_game(FALSE, 0);
        return;
      }
    }
    return;
  }

  if ((gGame.timeOpt != TIME_NONE || gGame.challenge == BLITZ) &&
      gGame.gameMode != GMODE_PUZZLE) {
    u8 cp = gGame.currentPlayer;
    if (gGame.timeFrames[cp] > 0) {
      gGame.timeFrames[cp]--;
      if (gGame.timeFrames[cp] == hurry_threshold_frames() &&
          !gGame.hurryPlayed[cp]) {
        gGame.hurryPlayed[cp] = TRUE;
        set_status(STATUS_HURRY, 75);
        audio_play_sfx(SFX_HURRY, 0);
        sync_bgm();
      }
      if (gGame.timeFrames[cp] == 0) {
        finish_game(TRUE, cp);
        return;
      }
    }
  }

  if (!reversi_is_human_turn()) {
    if (gGame.aiThinkFrames > 0) {
      gGame.aiThinkFrames--;
    } else {
      u8 lvl = gGame.aiLevel;
      u8 move;
      if (gGame.gameMode == GMODE_DEMO) {
        lvl = (gGame.currentPlayer == CELL_BLACK) ? 3 : 4;
      } else if (gGame.gameMode == GMODE_PUZZLE) {
        lvl = 3;
      }
      move = ai_choose_move(gGame.board, gGame.currentPlayer, lvl,
                            gGame.historyPos, gGame.historyLen, &gGame.rngSeed);
      if (move < BOARD_SIZE) {
        apply_move_internal(move, gGame.currentPlayer);
      }
    }
  }
}
