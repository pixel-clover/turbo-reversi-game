#include "render.h"
#include "ai.h"
#include "audio.h"
#include "puzzles.h"
#include "resources.h"
#include "reversi.h"
#include "save.h"
#include "themes.h"
#include "version.h"

static Sprite *sprCursor;
static Sprite *sprPlace;
static Sprite *sprCoach;
static Sprite *sprShield;
static Sprite *sprFx[MAX_FX];
static Sprite *sprCrit[MAX_FX];
static Sprite *sprFirework[MAX_FX];
static Sprite *sprFlips[MAX_FLIPS];

static u16 boardTilesBase = TILE_USER_INDEX;
static u16 scoreTilesBase;
static u16 scrollTilesBase;
static u16 dialogTilesBase = TILE_USER_INDEX;
static u16 damaskTilesBase = TILE_USER_INDEX;
static u16 portraitTilesBase = TILE_USER_INDEX;
static ScreenMode lastScreen = (ScreenMode)255;
static u8 titleMenuRow = 0;
static u8 pauseMenuRow = 0;
static u8 galleryIdx = 0;
static u8 jukeboxBgmIdx = 0;
static u8 jukeboxSfxIdx = 0;
static u8 saveDataMenuRow = 0;
static u8 saveDataSuspSlot = 0;
static u8 saveDataRplSlot = 0;
static bool saveDataConfirm = FALSE;
static bool gameoverReplaySaved = FALSE;
static u8 loadedHudRival = 255;
static bool hudPortraitMapped = FALSE;
static bool menuDirty = TRUE;
static bool suppressPalWrites = FALSE;
static const u16 BLACK_PAL64[64] = {0};
static u16 animTick = 0;
static u16 splashTick = 0;
static s16 curScreenX = 16 + 3 * 24;
static s16 curScreenY = 16 + 2 * 24;

static const TileSet *const PORT_LG_TS[5] = {
    &ts_port_lg_0, &ts_port_lg_1, &ts_port_lg_2, &ts_port_lg_3, &ts_port_lg_4};
static const Palette *const PORT_LG_PAL[5] = {&pal_port_lg_0, &pal_port_lg_1,
                                              &pal_port_lg_2, &pal_port_lg_3,
                                              &pal_port_lg_4};
static const TileSet *const PORT_SM_TS[5] = {
    &ts_port_sm_0, &ts_port_sm_1, &ts_port_sm_2, &ts_port_sm_3, &ts_port_sm_4};
static const Palette *const PORT_SM_PAL[5] = {&pal_port_sm_0, &pal_port_sm_1,
                                              &pal_port_sm_2, &pal_port_sm_3,
                                              &pal_port_sm_4};

void render_apply_theme(void) {
  static u8 loadedBoard = 255;
  static const TileSet *const boards[] = {&ts_board_cells, &ts_board_1,
                                          &ts_board_2, &ts_board_3};
  if (loadedBoard != saveData.themeIndex) {
    loadedBoard = saveData.themeIndex % NUM_THEMES;
    VDP_loadTileSet(boards[loadedBoard], boardTilesBase, DMA);
  }
  u16 pal[64];
  u8 i;
  const ThemeDef *t = themes_get(saveData.themeIndex);
  for (i = 0; i < 64; i++)
    pal[i] = t->pal[i];
  themes_apply_disc_skin(pal, saveData.discSkin);
  if (loadedHudRival < 5 &&
      (gGame.screen == SMODE_TITLE || gGame.screen == SMODE_PLAYING ||
       gGame.screen == SMODE_PAUSED || gGame.screen == SMODE_GAMEOVER ||
       gGame.screen == SMODE_REPLAY)) {
    for (i = 0; i < 13; i++) {
      pal[48 + i] = PORT_SM_PAL[loadedHudRival]->data[i];
    }
  }
  if (!suppressPalWrites) {
    PAL_setColors(0, pal, 64, CPU);
    VDP_setBackgroundColor(0);
  }
}

void render_set_title_cursor(u8 row) {
  titleMenuRow = row;
  menuDirty = TRUE;
}

void render_set_pause_cursor(u8 row) {
  pauseMenuRow = row;
  menuDirty = TRUE;
}

void render_set_gallery_index(u8 idx) {
  galleryIdx = (u8)(idx % 5);
  menuDirty = TRUE;
}

void render_set_jukebox_state(u8 bgmIdx, u8 sfxIdx) {
  jukeboxBgmIdx = bgmIdx;
  jukeboxSfxIdx = sfxIdx;
  menuDirty = TRUE;
}

void render_set_savedata_state(u8 row, u8 suspSlot, u8 rplSlot,
                               bool confirming) {
  saveDataMenuRow = row;
  saveDataSuspSlot = (u8)(suspSlot % NUM_SUSPEND_SLOTS);
  saveDataRplSlot = (u8)(rplSlot % NUM_REPLAY_SLOTS);
  saveDataConfirm = confirming;
  menuDirty = TRUE;
}

void render_set_replay_saved(bool saved) {
  gameoverReplaySaved = saved;
  menuDirty = TRUE;
}

static void load_hud_portrait(u8 rivalIdx) {
  u16 r, c;
  if (rivalIdx >= 5)
    rivalIdx = 0;
  static const TileSet *const faces[] = {&ts_faces_0, &ts_faces_1, &ts_faces_2,
                                         &ts_faces_3, &ts_faces_4};
  static u8 lastFace;
  u8 face = gGame.screen == SMODE_PLAYING ? gGame.rivalMood : MOOD_IDLE;
  if (gGame.screen == SMODE_PLAYING && (animTick % 180) < 5)
    face = 4;
  if (loadedHudRival != rivalIdx) {
    VDP_loadTileSet(faces[rivalIdx], portraitTilesBase + 36, DMA);
    VDP_loadTileSet(PORT_SM_TS[rivalIdx], portraitTilesBase, DMA);
    if (!suppressPalWrites) {
      PAL_setColors(48, PORT_SM_PAL[rivalIdx]->data, 13, CPU);
    }
    loadedHudRival = rivalIdx;
    hudPortraitMapped = FALSE;
  }
  if (hudPortraitMapped && lastFace == face)
    return;
  lastFace = face;
  for (r = 0; r < 6; r++) {
    for (c = 0; c < 6; c++) {
      VDP_setTileMapXY(
          BG_A,
          TILE_ATTR_FULL(PAL3, FALSE, FALSE, FALSE,
                         portraitTilesBase + face * 36 + r * 6 + c),
          (u16)((gGame.screen == SMODE_TITLE ? 26 : 30) + c), (u16)(12 + r));
    }
  }
  hudPortraitMapped = TRUE;
}

static void load_lg_portrait(u8 rivalIdx, u16 tx, u16 ty, bool locked) {
  u16 r, c;
  if (rivalIdx >= 5)
    rivalIdx = 0;
  VDP_loadTileSet(PORT_LG_TS[rivalIdx], portraitTilesBase, DMA);
  if (!suppressPalWrites) {
    if (locked) {
      u16 sil[16];
      u8 i;
      sil[0] = 0x000;
      for (i = 1; i < 16; i++)
        sil[i] = 0x222;
      PAL_setColors(16, sil, 16, CPU);
    } else {
      PAL_setColors(16, PORT_LG_PAL[rivalIdx]->data, 16, CPU);
    }
  }
  for (r = 0; r < 14; r++) {
    for (c = 0; c < 14; c++) {
      VDP_setTileMapXY(BG_A,
                       TILE_ATTR_FULL(PAL1, TRUE, FALSE, FALSE,
                                      portraitTilesBase + r * 14 + c),
                       (u16)(tx + c), (u16)(ty + r));
    }
  }
}

static void hide_all_sprites(void) {
  u8 i;
  SPR_setVisibility(sprCursor, HIDDEN);
  SPR_setVisibility(sprPlace, HIDDEN);
  SPR_setVisibility(sprCoach, HIDDEN);
  SPR_setVisibility(sprShield, HIDDEN);
  for (i = 0; i < MAX_FX; i++) {
    SPR_setVisibility(sprFx[i], HIDDEN);
    SPR_setVisibility(sprCrit[i], HIDDEN);
    SPR_setVisibility(sprFirework[i], HIDDEN);
  }
  for (i = 0; i < MAX_FLIPS; i++)
    SPR_setVisibility(sprFlips[i], HIDDEN);
}

static bool is_cell_animating(u8 pos) {
  u8 i;
  if (gGame.placeAnim.active && gGame.placeAnim.pos == pos)
    return TRUE;
  if (!gGame.animatingFlips)
    return FALSE;
  for (i = 0; i < MAX_FLIPS; i++) {
    if (gGame.flips[i].active && gGame.flips[i].pos == pos)
      return TRUE;
  }
  return FALSE;
}

static void draw_cell(u8 row, u8 col, u8 block) {
  u16 tx = (u16)(2 + col * 3);
  u16 ty = (u16)(2 + row * 3);
  u16 base = (u16)(boardTilesBase + block * 9);
  u8 r, c;
  for (r = 0; r < 3; r++) {
    for (c = 0; c < 3; c++) {
      VDP_setTileMapXY(
          BG_A, TILE_ATTR_FULL(PAL1, FALSE, FALSE, FALSE, base + r * 3 + c),
          (u16)(tx + c), (u16)(ty + r));
    }
  }
}

static void redraw_board(void) {
  u8 pos;
  bool showHints = (saveData.hintsEnabled != 0) && reversi_is_human_turn() &&
                   (gGame.screen == SMODE_PLAYING);
  for (pos = 0; pos < BOARD_SIZE; pos++) {
    u8 r = (u8)(pos >> 3);
    u8 c = (u8)(pos & 7);
    u8 cell = gGame.board[pos];
    u8 block = 0;
    bool isBonus =
        (gGame.gameMode == GMODE_ARCADE && gGame.bonusMask[pos] != 0);
    bool isShield = (gGame.gameMode == GMODE_ARCADE && pos == gGame.shieldPos);
    if (is_cell_animating(pos)) {
      block = isBonus ? 9 : 0;
    } else if (cell == CELL_BLOCKED) {
      block = 8;
    } else if (cell == CELL_BLACK) {
      if (gGame.previewMask[pos])
        block = 6;
      else if (isBonus || isShield)
        block = 10;
      else
        block = (pos == gGame.lastMove) ? 4 : 2;
    } else if (cell == CELL_WHITE) {
      if (gGame.previewMask[pos])
        block = 7;
      else if (isBonus || isShield)
        block = 11;
      else
        block = (pos == gGame.lastMove) ? 5 : 3;
    } else if (isBonus) {
      block = 9;
    } else if (showHints && gGame.legalMask[pos]) {
      block = 1;
    }
    draw_cell(r, c, block);
  }
  gGame.boardDirty = FALSE;
}

static void fill_damask_bg(void) {
  u16 r, c;
  for (r = 0; r < 28; r++) {
    u16 rowOff = (r & 1) * 2;
    for (c = 0; c < 40; c++) {
      u16 tile = (u16)(damaskTilesBase + rowOff + (c & 1));
      VDP_setTileMapXY(BG_B, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, tile), c,
                       r);
    }
  }
}

static void draw_dialog_box_plane(VDPPlane plane, u16 x, u16 y, u16 w, u16 h) {
  u16 r, c;
  bool prio = (plane == BG_A);
  for (r = 0; r < h; r++) {
    for (c = 0; c < w; c++) {
      u8 tileOff = 4;
      if (r == 0 && c == 0)
        tileOff = 0;
      else if (r == 0 && c == w - 1)
        tileOff = 2;
      else if (r == h - 1 && c == 0)
        tileOff = 6;
      else if (r == h - 1 && c == w - 1)
        tileOff = 8;
      else if (r == 0)
        tileOff = 1;
      else if (r == h - 1)
        tileOff = 7;
      else if (c == 0)
        tileOff = 3;
      else if (c == w - 1)
        tileOff = 5;

      VDP_setTileMapXY(
          plane,
          TILE_ATTR_FULL(PAL0, prio, FALSE, FALSE, dialogTilesBase + tileOff),
          (u16)(x + c), (u16)(y + r));
    }
  }
}

static void draw_dialog_box(u16 x, u16 y, u16 w, u16 h) {
  draw_dialog_box_plane(BG_A, x, y, w, h);
}

static void format_timer(char *buf, u32 frames) {

  u32 fps = (u32)reversi_fps();
  u32 totalSec = (frames + fps - 1) / fps;
  u32 min = totalSec / 60;
  u32 sec = totalSec % 60;
  sprintf(buf, "%02lu:%02lu", (unsigned long)min, (unsigned long)sec);
}

static void draw_score(u8 player, u16 score, u16 y) {
  bool active = gGame.currentPlayer == player;
  u16 palette = active ? PAL3 : PAL0;
  char clock[10];
  VDP_setTextPalette(palette);
  VDP_drawTextBGFill(BG_A,
                     player == CELL_BLACK ? (active ? ">BLK" : " BLK")
                                          : (active ? ">WHT" : " WHT"),
                     30, y, 6);
  if (gGame.timeOpt != TIME_NONE || gGame.challenge == BLITZ) {
    format_timer(clock, gGame.timeFrames[player]);
    if (gGame.timeFrames[player] <= 30UL * reversi_fps())
      VDP_setTextPalette(PAL2);
    VDP_drawTextBGFill(BG_A, clock, 30, y + 1, 6);
  } else
    VDP_drawTextBGFill(BG_A, active ? "TURN" : "", 30, y + 1, 6);
  for (u8 i = 0; i < 4; i++) {
    u16 tile =
        scoreTilesBase + (i / 2) * 10 + ((i & 1) ? score % 10 : score / 10);
    VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(palette, FALSE, FALSE, FALSE, tile),
                     36 + (i & 1), y + i / 2);
  }
}

static void draw_hud(void) {
  char buf[16];
  char tbuf[10];
  const char *st = "YOUR TURN";
  u8 stPal = PAL0;

  VDP_setTextPalette(PAL3);
  if (gGame.challenge == RUSH || gGame.challenge == SURVIVAL) {
    format_timer(tbuf, gGame.runFrames);
    if (gGame.runFrames <= 30UL * reversi_fps())
      VDP_setTextPalette(PAL2);
    sprintf(buf, "%02u  %s", gGame.stage, tbuf);
  } else
    sprintf(buf, "MOVES  %02u", gGame.legalCount);
  VDP_drawTextBGFill(BG_A, buf, 29, 2, 9);

  draw_score(CELL_BLACK, gGame.countBlack, 4);
  draw_score(CELL_WHITE, gGame.countWhite, 7);

  /* Balance bar */
  {
    u16 total = gGame.countBlack + gGame.countWhite;
    u8 blkBars =
        (total > 0) ? (u8)((gGame.countBlack * 8 + total / 2) / total) : 4;
    u8 k;
    buf[0] = '[';
    for (k = 0; k < 8; k++)
      buf[1 + k] = (k < blkBars) ? '=' : '-';
    buf[9] = ']';
    buf[10] = '\0';
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, buf, 28, 10, 10);
  }

  /* Live 48x48 Rival Portrait */
  {
    u8 rivalIdx = 1;
    if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_TOURNEY ||
        gGame.gameMode == GMODE_ARCADE) {
      rivalIdx = (u8)(reversi_active_ai_level() - 1);
    } else if (gGame.gameMode == GMODE_DEMO) {
      rivalIdx = (gGame.currentPlayer == CELL_BLACK) ? 2 : 3;
    }
    load_hud_portrait(rivalIdx);

    VDP_setTextPalette((gGame.rivalMood == MOOD_SHOCK) ? PAL2 : PAL3);
    if (gGame.rivalMood == MOOD_SHOCK)
      VDP_drawTextBGFill(BG_A, "!!", 36, 12, 2);
    else if (gGame.rivalMood == MOOD_THINK)
      VDP_drawTextBGFill(BG_A, "..", 36, 12, 2);
    else if (gGame.rivalMood == MOOD_SMUG)
      VDP_drawTextBGFill(BG_A, "* ", 36, 12, 2);
    else
      VDP_drawTextBGFill(BG_A, "  ", 36, 12, 2);
  }

  if (gGame.screen == SMODE_REPLAY) {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, "REPLAY", 28, 19, 10);
    VDP_setTextPalette(PAL0);
    sprintf(buf, "MV %02u/%02u", gGame.replayIndex, gGame.historyLen);
    VDP_drawTextBGFill(BG_A, buf, 28, 20, 10);
    if (gGame.replayAnalysisValid && gGame.replayBestMove < BOARD_SIZE) {
      const char *verdict = "OPTIMAL!";
      u8 vPal = PAL3;
      if (gGame.replayEvalSwing >= 40) {
        verdict = "BLUNDER!";
        vPal = PAL2;
      } else if (gGame.replayEvalSwing >= 15) {
        verdict = "INACC.";
        vPal = PAL2;
      } else if (gGame.replayEvalSwing > 0) {
        verdict = "GOOD MOVE";
        vPal = PAL0;
      }
      VDP_setTextPalette(PAL3);
      sprintf(buf, "BEST: %c%u", 'A' + (gGame.replayBestMove & 7),
              (unsigned)((gGame.replayBestMove >> 3) + 1));
      VDP_drawTextBGFill(BG_A, buf, 28, 21, 10);
      VDP_setTextPalette(vPal);
      VDP_drawTextBGFill(BG_A, verdict, 28, 20, 10);
    } else {
      VDP_setTextPalette(PAL3);
      VDP_drawTextBGFill(BG_A, gGame.replayAuto ? "AUTO PLAY" : "STEP MODE", 28,
                         21, 10);
    }
    VDP_setTextPalette(PAL0);
    VDP_drawTextBGFill(
        BG_A, gGame.replayAnalysisValid ? "UP:RETRY" : "L/R:STEP", 28, 23, 10);
    VDP_drawTextBGFill(BG_A, "A:AU C:AN", 28, 24, 10);
    VDP_drawTextBGFill(BG_A, "B/ST:EXIT", 28, 25, 10);
    return;
  }

  /* Row 19: Opponent / Puzzle / Mode header */
  VDP_setTextPalette(PAL0);
  if (gGame.gameMode == GMODE_PUZZLE) {
    sprintf(buf, "PUZ %02u/%02u", (unsigned)(gGame.puzzleIndex + 1),
            (unsigned)NUM_PUZZLES);
    VDP_drawTextBGFill(BG_A, buf, 28, 19, 10);
    VDP_setTextPalette(PAL3);
    sprintf(buf, "%-10s", gPuzzles[gGame.puzzleIndex].goalDesc);
    VDP_drawTextBGFill(BG_A, buf, 28, 20, 10);
  } else if (gGame.gameMode == GMODE_2P) {
    VDP_drawTextBGFill(BG_A, "2P MANUAL", 28, 19, 10);
    sprintf(buf, "UNDO: %u", gGame.undoCount);
    VDP_drawTextBGFill(BG_A, buf, 28, 20, 10);
  } else {
    u8 lvl = (gGame.gameMode == GMODE_DEMO)
                 ? ((gGame.currentPlayer == CELL_BLACK) ? 3 : 4)
                 : reversi_active_ai_level();
    sprintf(buf, "%-11s", ai_hud_name(lvl));
    VDP_drawTextBGFill(BG_A, buf, 28, 19, 11);
    VDP_setTextPalette(PAL3);
    sprintf(buf, "%-10s", ai_mood_quip(lvl, (u8)gGame.rivalMood));
    VDP_drawTextBGFill(BG_A, buf, 28, 20, 10);
  }

  /* Row 21: Status or live flip-count preview */
  if (gGame.statusFrames > 0 || gGame.screen == SMODE_GAMEOVER) {
    switch (gGame.status) {
    case STATUS_CPU_THINK:
      st = "CPU THINK";
      stPal = PAL3;
      break;
    case STATUS_PASS:
      st = gGame.currentPlayer == CELL_BLACK ? "WHITE PASS" : "BLACK PASS";
      stPal = PAL2;
      break;
    case STATUS_HURRY:
      st = "HURRY!!";
      stPal = PAL2;
      break;
    case STATUS_UNDO_OK:
      st = "UNDO OK";
      stPal = PAL3;
      break;
    case STATUS_NO_UNDO:
      st = "NO UNDO";
      stPal = PAL2;
      break;
    case STATUS_INVALID:
      st = "BAD MOVE";
      stPal = PAL2;
      break;
    case STATUS_CORNER:
      st = "CORNER!!";
      stPal = PAL3;
      break;
    case STATUS_NICE_FLIP:
      st = "NICE FLIP!";
      stPal = PAL3;
      break;
    case STATUS_COACH:
      st = gGame.coachReason;
      stPal = PAL3;
      break;
    case STATUS_PUZ_SOLVED:
      st = "SOLVED!";
      stPal = PAL3;
      break;
    case STATUS_PUZ_FAIL:
      st = "TRY AGAIN";
      stPal = PAL2;
      break;
    case STATUS_TIME_OVER:
      st = "TIME OVER";
      stPal = PAL2;
      break;
    case STATUS_BLACK_WIN:
      st = "BLK WINS!";
      stPal = PAL3;
      break;
    case STATUS_WHITE_WIN:
      st = "WHT WINS!";
      stPal = PAL3;
      break;
    case STATUS_DRAW:
      st = "DRAW GAME";
      stPal = PAL3;
      break;
    case STATUS_BONUS_2X:
      st = "2X BONUS!";
      stPal = PAL3;
      break;
    case STATUS_SHIELDED:
      st = "SHIELDED!";
      stPal = PAL3;
      break;
    case STATUS_SWAPPED:
      st = "SWAPPED!!";
      stPal = PAL3;
      break;
    case STATUS_SMASHED:
      st = "SMASHED!!";
      stPal = PAL3;
      break;
    case STATUS_NO_SKILL:
      st = "NO SKILL!";
      stPal = PAL2;
      break;
    default:
      st = reversi_is_human_turn() ? "YOUR TURN" : "CPU THINK";
      stPal = reversi_is_human_turn() ? PAL0 : PAL3;
      break;
    }
    VDP_setTextPalette(stPal);
    VDP_drawTextBGFill(BG_A, st, 28, 21, 11);
  } else if (gGame.screen == SMODE_PLAYING && reversi_is_human_turn() &&
             !gGame.animatingFlips) {
    u8 pos = (u8)((gGame.cursorRow << 3) | gGame.cursorCol);
    u8 fcnt = reversi_get_flips(gGame.board, pos, gGame.currentPlayer, NULL);
    char colCh = (char)('A' + gGame.cursorCol);
    u8 rowNum = (u8)(gGame.cursorRow + 1);
    if (fcnt > 0) {
      VDP_setTextPalette(PAL3);
      if (gGame.danger && saveData.hintsEnabled) {
        VDP_setTextPalette(PAL2);
        sprintf(buf, "CORNER RISK");
      } else if (pos == 0 || pos == 7 || pos == 56 || pos == 63) {
        sprintf(buf, "%c%u CORNER!", colCh, rowNum);
      } else {
        sprintf(buf, "%c%u +%u FLIP", colCh, rowNum, fcnt);
      }
    } else {
      VDP_setTextPalette(PAL0);
      sprintf(buf, "YOUR TURN ");
    }
    VDP_drawTextBGFill(BG_A, buf, 28, 21, 11);
  } else if (gGame.screen == SMODE_PAUSED) {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, "PAUSED    ", 28, 21, 11);
  } else {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, "CPU THINK", 28, 21, 11);
  }

  /* Footer rows 23..25 */
  VDP_setTextPalette(PAL0);
  if (gGame.gameMode == GMODE_ARCADE) {
    const char *sk = (gGame.arcadeSkill == SKILL_SHIELD) ? "SHLD"
                     : (gGame.arcadeSkill == SKILL_SWAP) ? "SWAP"
                                                         : "SMSH";
    VDP_setTextPalette(gGame.skillUsed ? PAL2 : PAL3);
    sprintf(buf, "SKL:%s %u", sk, gGame.chargesLeft);
    VDP_drawTextBGFill(BG_A, buf, 28, 23, 11);
    VDP_setTextPalette(PAL0);
    VDP_drawTextBGFill(BG_A, reversi_undo_locked() ? "A:PLACE" : "A:PUT B:UN",
                       28, 24, 10);
    VDP_drawTextBGFill(BG_A, "C:SKL ST:M", 28, 25, 10);
  } else if (gGame.gameMode == GMODE_PUZZLE) {
    VDP_setTextPalette(PAL3);
    sprintf(buf, "MOVES:%2u", gGame.puzzleMovesLeft);
    VDP_drawTextBGFill(BG_A, buf, 28, 23, 11);
    VDP_setTextPalette(PAL0);
    VDP_drawTextBGFill(BG_A, "A:PUT C:AI", 28, 24, 10);
    VDP_drawTextBGFill(BG_A, "ST:PAUSE", 28, 25, 10);
  } else if (gGame.gameMode == GMODE_DEMO) {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, "DEMO MODE", 28, 23, 11);
    VDP_setTextPalette(PAL0);
    VDP_drawTextBGFill(BG_A, "CPU VS CPU", 28, 24, 10);
    VDP_drawTextBGFill(BG_A, "ANY:TITLE", 28, 25, 10);
  } else if (gGame.gameMode == GMODE_2P) {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBGFill(BG_A, "2P LOCAL", 28, 23, 11);
    VDP_setTextPalette(PAL0);
    VDP_drawTextBGFill(BG_A, reversi_undo_locked() ? "A:PLACE" : "A:PUT B:UN",
                       28, 24, 10);
    VDP_drawTextBGFill(BG_A, "C:AI ST:MN", 28, 25, 10);
  } else {
    if (gGame.challenge == CAMPAIGN)
      sprintf(buf, "CHAPTER %u", gGame.stage + 1);
    else if (gGame.challenge == BLITZ)
      sprintf(buf, "BLITZ");
    else if (gGame.challenge == SURVIVAL)
      sprintf(buf, "SURVIVAL");
    else if (gGame.challenge == PRACTICE)
      sprintf(buf, "PRACTICE");
    else
      sprintf(buf, "ELO:%4u", saveData.elo);
    VDP_drawTextBGFill(BG_A, buf, 28, 23, 11);
    VDP_drawTextBGFill(BG_A, reversi_undo_locked() ? "A:PLACE" : "A:PUT B:UN",
                       28, 24, 10);
    VDP_drawTextBGFill(BG_A, "C:AI ST:MN", 28, 25, 10);
  }
}

static void draw_scroll_arrows(void) {
  u16 tile = scrollTilesBase + 5 + ((animTick >> 5) & 1);
  VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL3, FALSE, FALSE, FALSE, tile), 24,
                   11);
  VDP_setTileMapXY(BG_A, TILE_ATTR_FULL(PAL3, FALSE, TRUE, FALSE, tile), 24,
                   19);
}

static void draw_home(void) {
  static const char *const names[] = {
      "SINGLE PLAYER", "TOURNAMENT",  "PUZZLES",  "ARCADE",
      "TWO PLAYERS",   "DEMO",        "GALLERY",  "JUKEBOX",
      "SAVE DATA",     "CONTINUE",    "BLITZ",    "SURVIVAL",
      "PUZZLE RUSH",   "BOSS BATTLE", "CAMPAIGN", "CUSTOM ARCADE",
      "SETTINGS"};
  static const char *const tips[] = {
      "A:SETUP  START:PLAY", "A:SETUP  START:PLAY",  "A:SETUP  START:PLAY",
      "A:SETUP  START:PLAY", "A:SETUP  START:PLAY",  "CPU VS CPU",
      "RIVAL PORTRAITS",     "MUSIC AND EFFECTS",    "SAVES AND REPLAYS",
      "RESUME MATCH",        "60 SEC PER SIDE",      "5 MIN FOR ALL RIVALS",
      "3 MIN TO SOLVE",      "BOSS SHIELDS MOVE 10", "5 RIVALS  WIN TO ADVANCE",
      "A:RULES  START:PLAY", "GAME PREFERENCES"};
  u8 selected = reversi_home_index();
  u8 row, item = selected;
  bool resume = save_has_suspend();
  u8 total = resume ? HOME_COUNT : HOME_COUNT - 1;
  u8 index = selected - (!resume && selected > GMODE_CONTINUE);
  char buf[28];
  for (row = 0; row < 2; row++) {
    item = (item + HOME_COUNT - 1) % HOME_COUNT;
    if (item == GMODE_CONTINUE && !resume)
      item--;
  }
  for (row = 0; row < 5; row++) {
    VDP_setTextPalette(item == selected ? PAL3 : PAL0);
    sprintf(buf, "%c %s", item == selected ? '>' : ' ', names[item]);
    VDP_drawTextBGFill(BG_A, buf, 8, 11 + row * 2, 17);
    item = (item + 1) % HOME_COUNT;
    if (item == GMODE_CONTINUE && !resume)
      item++;
  }
  VDP_setTextPalette(PAL3);
  if (gGame.challenge == CAMPAIGN) {
    sprintf(buf, "B:CHAPTER %u  START:GO", gGame.chapter + 1);
    VDP_drawTextBGFill(BG_A, buf, 8, 21, 24);
  } else
    VDP_drawTextBGFill(BG_A, tips[selected], 8, 21, 24);
  VDP_setTextPalette(PAL0);
  VDP_drawTextBGFill(
      BG_A, saveData.fastFlips ? "C:FLIPS FAST" : "C:FLIPS NORMAL", 8, 23, 24);
  VDP_drawTextBGFill(BG_A, "UP/DOWN   A/START:GO", 8, 25, 24);
  VDP_setTextPalette(PAL3);
  sprintf(buf, "%02u/%02u", index + 1, total);
  VDP_drawTextBG(BG_A, buf, 26, 23);

  // Seven tiles in two-pixel units, with a thumb proportional to five visible
  // rows.
  u8 size = (28 * 5 + total / 2) / total;
  u8 top = index * (28 - size) / (total - 1);
  for (row = 0; row < 7; row++) {
    u8 start = row * 4, end = start + 4;
    u8 filled = 0;
    if (start < top + size && end > top)
      filled =
          (end < top + size ? end : top + size) - (start > top ? start : top);
    VDP_setTileMapXY(BG_A,
                     TILE_ATTR_FULL(PAL3, FALSE, start >= top, FALSE,
                                    scrollTilesBase + filled),
                     24, 12 + row);
  }
  draw_scroll_arrows();
  load_hud_portrait(gGame.challenge == CAMPAIGN ? gGame.chapter
                    : gGame.challenge == BOSS   ? 4
                                                : gGame.aiLevel - 1);
}

static void draw_settings(void) {
  static const char *const labels[] = {
      "THEME",      "DISC SKIN",        "MUSIC", "SOUND", "MOVE HINTS",
      "FLIP SPEED", "RESTORE DEFAULTS", "BACK"};
  const char *values[] = {themes_get(saveData.themeIndex)->name,
                          themes_disc_skin_name(saveData.discSkin),
                          audio_game_bgm_name(saveData.bgmIndex),
                          saveData.soundEnabled ? "ON" : "OFF",
                          saveData.hintsEnabled ? "ON" : "OFF",
                          saveData.fastFlips ? "FAST" : "NORMAL"};
  char buf[28];
  VDP_setTextPalette(PAL3);
  VDP_drawTextBGFill(BG_A, "     SETTINGS", 11, 7, 18);
  for (u8 i = 0; i < 8; i++) {
    bool selected = titleMenuRow == i;
    VDP_setTextPalette(selected ? PAL3 : PAL0);
    if (i == 6 && gGame.confirmDefaults)
      sprintf(buf, "> RESET?  A:YES  B:NO");
    else if (i < 6)
      sprintf(buf, "%c %-11s %s", selected ? '>' : ' ', labels[i], values[i]);
    else
      sprintf(buf, "%c %s", selected ? '>' : ' ', labels[i]);
    VDP_drawTextBGFill(BG_A, buf, 8, 11 + i * 2, 24);
  }
}

static void draw_title_menu(void) {
  char buf[32];
  const char *modeStr = "1P FREE";
  const char *sideStr =
      (gGame.humanColor == CELL_BLACK) ? "BLACK (1ST)" : "WHITE (2ND)";
  const char *startStr = (gGame.startOpt == START_STD)   ? "STANDARD"
                         : (gGame.startOpt == START_XOT) ? "XOT RAND"
                                                         : "HANDICAP";
  const char *timeStr = "NONE";
  const ThemeDef *theme = themes_get(saveData.themeIndex);

  if (gGame.gameMode == GMODE_TOURNEY)
    modeStr = "TOURNAMENT";
  else if (gGame.gameMode == GMODE_PUZZLE)
    modeStr = "PUZZLES";
  else if (gGame.gameMode == GMODE_ARCADE)
    modeStr = "ARCADE";
  else if (gGame.gameMode == GMODE_2P)
    modeStr = "2P MANUAL";
  else if (gGame.gameMode == GMODE_DEMO)
    modeStr = "DEMO";
  else if (gGame.gameMode == GMODE_GALLERY)
    modeStr = "GALLERY";
  else if (gGame.gameMode == GMODE_JUKEBOX)
    modeStr = "JUKEBOX";
  else if (gGame.gameMode == GMODE_SAVEDATA)
    modeStr = "SAVE DATA";
  else if (gGame.gameMode == GMODE_CONTINUE)
    modeStr = "CONTINUE";

  if (gGame.timeOpt == TIME_5MIN)
    timeStr = "5 MINS";
  else if (gGame.timeOpt == TIME_15MIN)
    timeStr = "15 MINS";
  else if (gGame.timeOpt == TIME_30MIN)
    timeStr = "30 MINS";

  VDP_setTextPalette(PAL3);
  if (saveData.tourneyCleared) {
    VDP_drawTextBGFill(BG_A, "* GRAND CHAMPION *", 11, 7, 18);
  } else {
    sprintf(buf, "ELO:%4u %-9s", saveData.elo, save_rank_name(saveData.elo));
    VDP_drawTextBGFill(BG_A, buf, 11, 7, 18);
  }

  VDP_clearTextAreaBG(BG_A, 7, 11, 26, 15);
  hudPortraitMapped = FALSE;
  if (!gGame.setup) {
    draw_home();
    return;
  }
  if (gGame.gameMode == GMODE_SETTINGS) {
    draw_settings();
    return;
  }
  if (gGame.challenge == CUSTOM)
    modeStr = "CUSTOM ARCADE";
  VDP_setTextPalette((titleMenuRow == 0) ? PAL3 : PAL0);
  sprintf(buf, "%c MODE:  %-13s", (titleMenuRow == 0) ? '>' : ' ', modeStr);
  VDP_drawTextBGFill(BG_A, buf, 7, 11, 26);

  VDP_setTextPalette((titleMenuRow == 1) ? PAL3 : PAL0);
  if (gGame.gameMode == GMODE_CONTINUE) {
    u8 sm = 0, sl = 2;
    u16 sb = 2, sw = 2;
    if (save_suspend_peek(&sm, &sl, &sb, &sw)) {
      const char *mTag = (sm == GMODE_TOURNEY)  ? "TRN"
                         : (sm == GMODE_PUZZLE) ? "PUZ"
                         : (sm == GMODE_ARCADE) ? "ARC"
                         : (sm == GMODE_2P)     ? "2P"
                                                : "1P";
      sprintf(buf, "%c SAVE:  %s LV%u %02u-%02u",
              (titleMenuRow == 1) ? '>' : ' ', mTag, sl, sb, sw);
    } else {
      sprintf(buf, "%c SAVE:  READY       ", (titleMenuRow == 1) ? '>' : ' ');
    }
  } else if (gGame.gameMode == GMODE_PUZZLE) {
    bool solved =
        (saveData.puzzlesClearedMask & (1U << gGame.puzzleIndex)) != 0;
    sprintf(buf, "%c PUZ:   %02u %-9s%c", (titleMenuRow == 1) ? '>' : ' ',
            gGame.puzzleIndex + 1, gPuzzles[gGame.puzzleIndex].name,
            solved ? '*' : ' ');
  } else if (gGame.gameMode == GMODE_TOURNEY) {
    sprintf(buf, "%c STAGE: %u/4 %-9s", (titleMenuRow == 1) ? '>' : ' ',
            gGame.tourneyStage + 1,
            ai_short_name((u8)(gGame.tourneyStage + 1)));
  } else if (gGame.gameMode == GMODE_GALLERY ||
             gGame.gameMode == GMODE_JUKEBOX ||
             gGame.gameMode == GMODE_SAVEDATA) {
    sprintf(buf, "%c OPEN:  PRESS A/ST  ", (titleMenuRow == 1) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_2P) {
    sprintf(buf, "%c VS:    LOCAL 2P    ", (titleMenuRow == 1) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_DEMO) {
    sprintf(buf, "%c CPU:   LV3 VS LV4  ", (titleMenuRow == 1) ? '>' : ' ');
  } else {
    sprintf(buf, "%c CPU:   %-13s", (titleMenuRow == 1) ? '>' : ' ',
            ai_level_name(gGame.aiLevel));
  }
  VDP_drawTextBGFill(BG_A, buf, 7, 13, 26);

  VDP_setTextPalette((titleMenuRow == 2) ? PAL3 : PAL0);
  if (gGame.gameMode == GMODE_CONTINUE || gGame.gameMode == GMODE_GALLERY ||
      gGame.gameMode == GMODE_JUKEBOX || gGame.gameMode == GMODE_SAVEDATA) {
    sprintf(buf, "%c SIDE:  --          ", (titleMenuRow == 2) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_DEMO) {
    sprintf(buf, "%c SIDE:  AUTO        ", (titleMenuRow == 2) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_TOURNEY ||
             gGame.gameMode == GMODE_PUZZLE) {
    sprintf(buf, "%c SIDE:  BLACK (FIX) ", (titleMenuRow == 2) ? '>' : ' ');
  } else {
    sprintf(buf, "%c SIDE:  %-13s", (titleMenuRow == 2) ? '>' : ' ', sideStr);
  }
  VDP_drawTextBGFill(BG_A, buf, 7, 15, 26);

  VDP_setTextPalette((titleMenuRow == 3) ? PAL3 : PAL0);
  if (gGame.gameMode == GMODE_ARCADE) {
    const char *sk = (gGame.arcadeSkill == SKILL_SHIELD) ? "SHIELD"
                     : (gGame.arcadeSkill == SKILL_SWAP) ? "SWAP"
                                                         : "SMASH";
    sprintf(buf, "%c SKILL: %-13s", (titleMenuRow == 3) ? '>' : ' ', sk);
  } else if (gGame.gameMode == GMODE_CONTINUE ||
             gGame.gameMode == GMODE_GALLERY ||
             gGame.gameMode == GMODE_JUKEBOX ||
             gGame.gameMode == GMODE_SAVEDATA) {
    sprintf(buf, "%c START: --          ", (titleMenuRow == 3) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_TOURNEY) {
    sprintf(buf, "%c START: STANDARD    ", (titleMenuRow == 3) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_PUZZLE) {
    sprintf(buf, "%c START: PUZZLE      ", (titleMenuRow == 3) ? '>' : ' ');
  } else {
    sprintf(buf, "%c START: %-13s", (titleMenuRow == 3) ? '>' : ' ', startStr);
  }
  VDP_drawTextBGFill(BG_A, buf, 7, 17, 26);

  VDP_setTextPalette((titleMenuRow == 4) ? PAL3 : PAL0);
  if (gGame.gameMode == GMODE_CONTINUE || gGame.gameMode == GMODE_GALLERY ||
      gGame.gameMode == GMODE_JUKEBOX || gGame.gameMode == GMODE_SAVEDATA ||
      gGame.gameMode == GMODE_DEMO) {
    sprintf(buf, "%c TIMER: --          ", (titleMenuRow == 4) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_PUZZLE) {
    sprintf(buf, "%c TIMER: NONE (FIX)  ", (titleMenuRow == 4) ? '>' : ' ');
  } else {
    sprintf(buf, "%c TIMER: %-13s", (titleMenuRow == 4) ? '>' : ' ', timeStr);
  }
  VDP_drawTextBGFill(BG_A, buf, 7, 19, 26);

  VDP_setTextPalette((titleMenuRow == 5) ? PAL3 : PAL0);
  sprintf(buf, "%c THEME: %-13s", (titleMenuRow == 5) ? '>' : ' ', theme->name);
  VDP_drawTextBGFill(BG_A, buf, 7, 21, 26);

  VDP_setTextPalette((titleMenuRow == 6) ? PAL3 : PAL0);
  sprintf(buf, "%c HINTS: %-3s  SND: %-3s", (titleMenuRow == 6) ? '>' : ' ',
          saveData.hintsEnabled ? "ON" : "OFF",
          saveData.soundEnabled ? "ON" : "OFF");
  VDP_drawTextBGFill(BG_A, buf, 7, 23, 26);

  if (gGame.challenge == CUSTOM) {
    VDP_setTextPalette(titleMenuRow == 2 ? PAL3 : PAL0);
    sprintf(buf, "%c BLOCKS: %u", titleMenuRow == 2 ? '>' : ' ', gGame.blocks);
    VDP_drawTextBGFill(BG_A, buf, 7, 15, 26);
    VDP_setTextPalette(titleMenuRow == 4 ? PAL3 : PAL0);
    sprintf(buf, "%c CHARGES: %u", titleMenuRow == 4 ? '>' : ' ',
            gGame.charges);
    VDP_drawTextBGFill(BG_A, buf, 7, 19, 26);
  }
  {
    u16 verLen = (u16)strlen(GAME_VERSION_TAG);
    u16 verX = (u16)(33 - verLen);
    VDP_setTextPalette(PAL2);
    VDP_drawTextBGFill(BG_A, "A:PLAY B:BACK", 7, 25, (u16)(verX - 7));
    VDP_setTextPalette(PAL0);
    VDP_drawTextBG(BG_A, GAME_VERSION_TAG, verX, 25);
  }
}

static void draw_pause_overlay(void) {
  char buf[24];
  const ThemeDef *theme = themes_get(saveData.themeIndex);
  draw_dialog_box(3, 1, 22, 25);

  VDP_setTextPalette(PAL3);
  VDP_drawTextBG(BG_A, "== PAUSED ==", 8, 3);

  VDP_setTextPalette((pauseMenuRow == 0) ? PAL3 : PAL0);
  sprintf(buf, "%c RESUME", (pauseMenuRow == 0) ? '>' : ' ');
  VDP_drawTextBGFill(BG_A, buf, 5, 5, 18);

  VDP_setTextPalette((pauseMenuRow == 1) ? PAL3 : PAL0);
  if (gGame.gameMode == GMODE_PUZZLE) {
    sprintf(buf, "%c RETRY PUZZLE", (pauseMenuRow == 1) ? '>' : ' ');
  } else if (gGame.gameMode == GMODE_ARCADE) {
    sprintf(buf, "%c USE SKILL", (pauseMenuRow == 1) ? '>' : ' ');
  } else {
    sprintf(buf, reversi_undo_locked() ? "%c NO UNDO" : "%c UNDO MOVE",
            (pauseMenuRow == 1) ? '>' : ' ');
  }
  VDP_drawTextBGFill(BG_A, buf, 5, 7, 18);

  VDP_setTextPalette((pauseMenuRow == 2) ? PAL3 : PAL0);
  sprintf(buf, "%c COACH HINT", (pauseMenuRow == 2) ? '>' : ' ');
  VDP_drawTextBGFill(BG_A, buf, 5, 9, 18);

  VDP_setTextPalette((pauseMenuRow == 3) ? PAL3 : PAL0);
  sprintf(buf, "%c THEME: %-9s", (pauseMenuRow == 3) ? '>' : ' ', theme->name);
  VDP_drawTextBGFill(BG_A, buf, 5, 11, 18);

  VDP_setTextPalette((pauseMenuRow == 4) ? PAL3 : PAL0);
  sprintf(buf, "%c BGM:   %-9s", (pauseMenuRow == 4) ? '>' : ' ',
          audio_game_bgm_name(saveData.bgmIndex));
  VDP_drawTextBGFill(BG_A, buf, 5, 13, 18);

  VDP_setTextPalette((pauseMenuRow == 5) ? PAL3 : PAL0);
  sprintf(buf, "%c SKIN:  %-9s", (pauseMenuRow == 5) ? '>' : ' ',
          themes_disc_skin_name(saveData.discSkin));
  VDP_drawTextBGFill(BG_A, buf, 5, 15, 18);

  VDP_setTextPalette((pauseMenuRow == 6) ? PAL3 : PAL0);
  sprintf(buf, "%c HINTS: %-3s", (pauseMenuRow == 6) ? '>' : ' ',
          saveData.hintsEnabled ? "ON" : "OFF");
  VDP_drawTextBGFill(BG_A, buf, 5, 17, 18);

  VDP_setTextPalette((pauseMenuRow == 7) ? PAL3 : PAL0);
  sprintf(buf, "%c SOUND: %-3s", (pauseMenuRow == 7) ? '>' : ' ',
          saveData.soundEnabled ? "ON" : "OFF");
  VDP_drawTextBGFill(BG_A, buf, 5, 19, 18);

  VDP_setTextPalette((pauseMenuRow == 8) ? PAL3 : PAL0);
  sprintf(buf, gGame.challenge ? "%c NO SUSPEND" : "%c SAVE & QUIT",
          (pauseMenuRow == 8) ? '>' : ' ');
  VDP_drawTextBGFill(BG_A, buf, 5, 21, 18);

  VDP_setTextPalette((pauseMenuRow == 9) ? PAL3 : PAL0);
  sprintf(buf, "%c TITLE SCREEN", (pauseMenuRow == 9) ? '>' : ' ');
  VDP_drawTextBGFill(BG_A, buf, 5, 23, 18);

  VDP_setTextPalette(PAL0);
}

static void draw_gameover_overlay(void) {
  char buf[22];
  const char *headline = "DRAW GAME!";
  u8 headPal = PAL3;
  if (gGame.challenge == RUSH)
    headline = "RUSH COMPLETE";
  else if (gGame.challenge == CAMPAIGN && gGame.stage == 4 &&
           gGame.winner == gGame.humanColor)
    headline = "CHAMPION!";
  else if (gGame.gameMode == GMODE_PUZZLE) {
    headline = gGame.puzzleSolved ? "PUZZLE SOLVED!" : "OUT OF MOVES!";
    headPal = gGame.puzzleSolved ? PAL3 : PAL2;
  } else if (gGame.status == STATUS_TIME_OVER) {
    headline = "TIME OVER!";
    headPal = PAL2;
  } else if (gGame.countBlack > gGame.countWhite) {
    headline = "BLACK WINS!";
  } else if (gGame.countWhite > gGame.countBlack) {
    headline = "WHITE WINS!";
  }

  draw_dialog_box(3, 4, 22, 19);

  VDP_setTextPalette(headPal);
  VDP_drawTextBG(BG_A, headline, (u16)(14 - (strlen(headline) >> 1)), 6);

  VDP_setTextPalette(PAL0);
  sprintf(buf, "BLK %02u - WHT %02u", gGame.countBlack, gGame.countWhite);
  VDP_drawTextBG(BG_A, buf, 6, 8);

  if (gGame.challenge) {
    if (gGame.challenge == RUSH)
      sprintf(buf, "SOLVED: %u", gGame.stage);
    else if (gGame.challenge == SURVIVAL)
      sprintf(buf, "WINS: %u",
              gGame.stage + (gGame.winner == gGame.humanColor));
    else if (gGame.challenge == CAMPAIGN)
      sprintf(buf, "CHAPTER %u OF 5", gGame.stage + 1);
    else
      sprintf(buf, "UNRATED");
    VDP_drawTextBG(BG_A, buf, 6, 10);
  } else if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_TOURNEY ||
             gGame.gameMode == GMODE_ARCADE) {
    u8 lvl = reversi_active_ai_level();
    u8 idx = (u8)(lvl - 1);
    VDP_setTextPalette(PAL3);
    sprintf(buf, "ELO %4u %-9s", saveData.elo, save_rank_name(saveData.elo));
    VDP_drawTextBG(BG_A, buf, 5, 10);
    VDP_setTextPalette(PAL0);
    sprintf(buf, "VS %s %uW-%uL", ai_short_name(lvl), saveData.wins[idx],
            saveData.losses[idx]);
    VDP_drawTextBG(BG_A, buf, 5, 11);
  }

  if (gGame.bestFlipMove > 0) {
    VDP_setTextPalette(PAL3);
    sprintf(buf, "KEY: MV#%02u +%u FLIP", gGame.bestFlipMove,
            gGame.bestFlipCount);
    VDP_drawTextBG(BG_A, buf, 5, 13);
  }

  /* Compact momentum sparkline */
  if (gGame.historyLen > 0) {
    char bar[17];
    u8 k;
    for (k = 0; k < 16; k++) {
      u8 hi = (u8)((k * gGame.historyLen) / 16);
      s8 d = gGame.scoreDiffHist[hi];
      bar[k] = (d >= 8) ? '+' : ((d <= -8) ? '-' : '=');
    }
    bar[16] = '\0';
    VDP_setTextPalette(PAL0);
    VDP_drawTextBG(BG_A, bar, 6, 15);
  }

  VDP_setTextPalette(PAL2);
  if (gGame.challenge == PRACTICE)
    VDP_drawTextBG(BG_A, "A/ST: TITLE", 5, 17);
  else if (gGame.winner == gGame.humanColor &&
           (gGame.challenge == SURVIVAL ||
            (gGame.challenge == CAMPAIGN && gGame.stage < 4)))
    VDP_drawTextBG(BG_A, "A/ST: NEXT RIVAL", 5, 17);
  else if (gGame.gameMode == GMODE_PUZZLE && gGame.puzzleSolved) {
    VDP_drawTextBG(BG_A, "A/ST: NEXT PUZZLE", 5, 17);
  } else if (gGame.gameMode == GMODE_TOURNEY &&
             gGame.winner == gGame.humanColor && gGame.tourneyStage < 3) {
    VDP_drawTextBG(BG_A, "A/ST: NEXT STAGE", 5, 17);
  } else {
    VDP_drawTextBG(BG_A, "A/ST: PLAY AGAIN", 5, 17);
  }

  VDP_setTextPalette(PAL0);
  if (gGame.historyLen > 0) {
    VDP_drawTextBG(BG_A, "C:REPLAY   B:TITLE", 5, 19);
    VDP_setTextPalette(gameoverReplaySaved ? PAL3 : PAL0);
    VDP_drawTextBGFill(
        BG_A, gameoverReplaySaved ? "DN: REPLAY SAVED!" : "DN: SAVE REPLAY", 5,
        20, 18);
  } else {
    VDP_drawTextBG(BG_A, "B:    TITLE", 5, 19);
  }
}

static void draw_splash_screen(void) {
  u16 r, c;
  VDP_loadTileSet(&ts_splash_clover, portraitTilesBase, DMA);
  for (r = 0; r < 12; r++) {
    for (c = 0; c < 12; c++) {
      VDP_setTileMapXY(BG_A,
                       TILE_ATTR_FULL(PAL1, TRUE, FALSE, FALSE,
                                      portraitTilesBase + r * 12 + c),
                       (u16)(14 + c), (u16)(5 + r));
    }
  }
  VDP_setTextPalette(PAL0);
  VDP_drawTextBG(BG_A, "A PIXEL CLOVER GAME", 10, 19);
}

static void draw_vs_screen(void) {
  char buf[34];
  u8 lvl = reversi_active_ai_level();
  u8 rivalIdx = (u8)(lvl - 1);

  draw_dialog_box_plane(BG_B, 12, 1, 16, 16);
  draw_dialog_box_plane(BG_B, 4, 17, 32, 10);
  load_lg_portrait(rivalIdx, 13, 2, FALSE);

  VDP_setTextPalette(PAL3);
  sprintf(buf, "VS  %s", ai_level_name(lvl));
  VDP_drawTextBG(BG_A, buf, (u16)(20 - (strlen(buf) >> 1)), 19);

  VDP_setTextPalette(PAL0);
  if (gGame.challenge == CAMPAIGN)
    sprintf(buf, "CHAPTER %u / 5", lvl);
  else
    sprintf(buf, "%s (ELO %u)", ai_title_name(lvl), ai_elo(lvl));
  VDP_drawTextBG(BG_A, buf, (u16)(20 - (strlen(buf) >> 1)), 21);

  VDP_setTextPalette(PAL3);
  static const char *const story[] = {
      "FIRST, BEAT MY OPENING.", "CAN YOU GUARD THE EDGE?",
      "I CLAIM ONE CORNER.", "TWO CORNERS ARE MINE.", "TAKE MY CROWN."};
  sprintf(buf, "\"%s\"",
          gGame.challenge == CAMPAIGN ? story[lvl - 1] : ai_vs_quote(lvl));
  VDP_drawTextBG(BG_A, buf, (u16)(20 - (strlen(buf) >> 1)), 23);

  VDP_setTextPalette(PAL2);
  VDP_drawTextBG(BG_A, "PRESS ANY BUTTON", 12, 25);
}

static void draw_gallery_screen(void) {
  char buf[32];
  u8 lvl = (u8)(galleryIdx + 1);
  bool unlocked = (saveData.unlockedRivalsMask & (1U << galleryIdx)) != 0;

  if (menuDirty) {
    draw_dialog_box_plane(BG_B, 1, 1, 38, 26);
    draw_dialog_box_plane(BG_B, 2, 4, 16, 16);
    VDP_setTextPalette(PAL3);
    VDP_drawTextBG(BG_A, "== RIVAL ART GALLERY ==", 9, 2);
    VDP_setTextPalette(PAL2);
    VDP_drawTextBG(BG_A, "L/R:BROWSE  A:CHIME  B:BACK", 6, 24);
  }

  load_lg_portrait(galleryIdx, 3, 5, !unlocked);

  VDP_setTextPalette(PAL3);
  sprintf(buf, "%-12s %u/5", ai_level_name(lvl), lvl);
  VDP_drawTextBG(BG_A, buf, 19, 5);

  VDP_setTextPalette(PAL0);
  sprintf(buf, "%-18s", ai_title_name(lvl));
  VDP_drawTextBG(BG_A, buf, 19, 7);

  sprintf(buf, "RIVAL ELO: %-6u", ai_elo(lvl));
  VDP_drawTextBG(BG_A, buf, 19, 9);

  sprintf(buf, "RECORD: %uW-%uL-%uD", saveData.wins[galleryIdx],
          saveData.losses[galleryIdx], saveData.draws[galleryIdx]);
  VDP_drawTextBGFill(BG_A, buf, 19, 11, 18);

  if (unlocked) {
    VDP_setTextPalette(PAL3);
    VDP_drawTextBG(BG_A, "STATUS: UNLOCKED ", 19, 13);
    VDP_setTextPalette(PAL0);
    sprintf(buf, "\"%s\"", ai_vs_quote(lvl));
    VDP_drawTextBGFill(BG_A, buf, 3, 21, 34);
  } else {
    VDP_setTextPalette(PAL2);
    VDP_drawTextBG(BG_A, "STATUS: LOCKED   ", 19, 13);
    VDP_setTextPalette(PAL0);
    sprintf(buf, "DEFEAT %-10s TO UNLOCK", ai_short_name(lvl));
    VDP_drawTextBGFill(BG_A, buf, 3, 21, 34);
  }

  VDP_setTextPalette(PAL0);
  sprintf(buf, "YOUR ELO: %4u", saveData.elo);
  VDP_drawTextBG(BG_A, buf, 19, 16);
  sprintf(buf, "BEST STREAK: %u ", saveData.bestStreak);
  VDP_drawTextBG(BG_A, buf, 19, 18);
}

static void draw_jukebox_screen(void) {
  char buf[34];
  static const char *const BGM_LABELS[8] = {
      "TITLE LOUNGE (136)", "ZEN BALLAD (94)",   "BOSSA JAZZ (115)",
      "SWING JAZZ (150)",   "BLITZ RUSH (214)",  "HURRY TENSION",
      "NYX GROOVE (165)",   "DON HAM BOSS (188)"};
  static const char *const SFX_LABELS[13] = {
      "CURSOR TICK", "STONE CLACK",     "FLIP MARIMBA",   "CORNER BRASS",
      "COACH CHIME", "INVALID BUZZ",    "TURN PASS",      "UNDO STEP",
      "HURRY ALERT", "VICTORY FANFARE", "DEFEAT CADENCE", "MENU SELECT",
      "CLOVER CHIME"};
  u8 i;

  if (menuDirty) {
    draw_dialog_box_plane(BG_B, 3, 2, 34, 24);
    VDP_setTextPalette(PAL3);
    VDP_drawTextBG(BG_A, "== SOUND TEST / JUKEBOX ==", 7, 4);

    VDP_setTextPalette(PAL0);
    sprintf(buf, "BGM TRACK (L/R) %u/8:", (unsigned)((jukeboxBgmIdx % 8) + 1));
    VDP_drawTextBGFill(BG_A, buf, 6, 7, 28);
    VDP_setTextPalette(PAL3);
    sprintf(buf, "< %-18s >", BGM_LABELS[jukeboxBgmIdx % 8]);
    VDP_drawTextBGFill(BG_A, buf, 6, 9, 28);

    VDP_setTextPalette(PAL0);
    sprintf(buf,
            "SFX TEST (U/D) %02u/13:", (unsigned)((jukeboxSfxIdx % 13) + 1));
    VDP_drawTextBGFill(BG_A, buf, 6, 12, 28);
    VDP_setTextPalette(PAL3);
    sprintf(buf, "< %-18s >", SFX_LABELS[jukeboxSfxIdx % 13]);
    VDP_drawTextBGFill(BG_A, buf, 6, 14, 28);

    VDP_setTextPalette(PAL2);
    VDP_drawTextBG(BG_A, "A:PLAY SFX  C:STOP  B:BACK", 7, 22);
  }

  /* Animated 2-row retro level meter (flat when stopped/muted) */
  if (menuDirty || (animTick & 3) == 0) {
    char top[25], bot[25];
    bool playing =
        (audio_get_bgm() != BGM_NONE) && (saveData.soundEnabled != 0);
    for (i = 0; i < 12; i++) {
      if (!playing) {
        top[i * 2] = ' ';
        bot[i * 2] = '-';
      } else {
        u8 h = (u8)(1 + (((animTick >> 2) + i * 5) % 6));
        top[i * 2] = (h >= 5) ? '#' : ((h >= 4) ? '=' : ' ');
        bot[i * 2] = (h >= 3) ? '#' : '=';
      }
      top[i * 2 + 1] = ' ';
      bot[i * 2 + 1] = ' ';
    }
    top[24] = '\0';
    bot[24] = '\0';
    VDP_setTextPalette(PAL2);
    VDP_drawTextBG(BG_A, top, 8, 17);
    VDP_setTextPalette(PAL3);
    VDP_drawTextBG(BG_A, bot, 8, 18);
  }
}

static void draw_savedata_screen(void) {
  char buf[34];
  u8 puzCleared = 0, galUnlocked = 0, i;
  u8 sm = 0, sl = 2;
  u16 sb = 2, sw = 2;
  u8 rm = 0, rb = 0, rw = 0, rmv = 0;
  bool hasSusp = save_suspend_peek_slot(saveDataSuspSlot, &sm, &sl, &sb, &sw);
  bool hasRpl = save_replay_peek_slot(saveDataRplSlot, &rm, &rb, &rw, &rmv);

  for (i = 0; i < NUM_PUZZLES; i++) {
    if (saveData.puzzlesClearedMask & (1U << i))
      puzCleared++;
  }
  for (i = 0; i < 5; i++) {
    if (saveData.unlockedRivalsMask & (1U << i))
      galUnlocked++;
  }

  if (menuDirty) {
    draw_dialog_box_plane(BG_B, 3, 2, 34, 24);
    VDP_setTextPalette(PAL3);
    VDP_drawTextBG(BG_A, "== SAVE DATA MANAGER ==", 8, 4);
  }

  VDP_setTextPalette(PAL0);
  sprintf(buf, "ELO: %4u (%-9s)", saveData.elo, save_rank_name(saveData.elo));
  VDP_drawTextBGFill(BG_A, buf, 6, 6, 28);

  sprintf(buf, "BEST STREAK: %-2u  PUZ: %2u/%02u", saveData.bestStreak,
          puzCleared, (unsigned)NUM_PUZZLES);
  VDP_drawTextBGFill(BG_A, buf, 6, 8, 28);

  sprintf(buf, "GALLERY: %u/5     TRN: %s", galUnlocked,
          saveData.tourneyCleared ? "CLR" : "---");
  VDP_drawTextBGFill(BG_A, buf, 6, 10, 28);

  VDP_setTextPalette(hasSusp ? PAL3 : PAL0);
  if (hasSusp) {
    const char *mTag = (sm == GMODE_TOURNEY)  ? "TRN"
                       : (sm == GMODE_PUZZLE) ? "PUZ"
                       : (sm == GMODE_ARCADE) ? "ARC"
                       : (sm == GMODE_2P)     ? "2P"
                                              : "1P";
    sprintf(buf, "SUSP S%u: %s LV%u B%02u-W%02u",
            (unsigned)(saveDataSuspSlot + 1), mTag, sl, sb, sw);
  } else {
    sprintf(buf, "SUSP S%u: EMPTY", (unsigned)(saveDataSuspSlot + 1));
  }
  VDP_drawTextBGFill(BG_A, buf, 6, 12, 28);

  VDP_setTextPalette(hasRpl ? PAL3 : PAL0);
  if (hasRpl) {
    const char *rTag = (rm == GMODE_TOURNEY)  ? "TRN"
                       : (rm == GMODE_PUZZLE) ? "PUZ"
                       : (rm == GMODE_ARCADE) ? "ARC"
                       : (rm == GMODE_2P)     ? "2P"
                                              : "1P";
    sprintf(buf, "RPL  S%u: %s B%02u-W%02u %2uM",
            (unsigned)(saveDataRplSlot + 1), rTag, rb, rw, rmv);
  } else {
    sprintf(buf, "RPL  S%u: EMPTY", (unsigned)(saveDataRplSlot + 1));
  }
  VDP_drawTextBGFill(BG_A, buf, 6, 14, 28);

  VDP_setTextPalette((saveDataMenuRow == 0) ? PAL3 : PAL0);
  sprintf(buf, "%c RESUME SUSP SLOT %u", (saveDataMenuRow == 0) ? '>' : ' ',
          (unsigned)(saveDataSuspSlot + 1));
  VDP_drawTextBGFill(BG_A, buf, 6, 16, 28);

  VDP_setTextPalette((saveDataMenuRow == 1) ? PAL3 : PAL0);
  sprintf(buf, "%c CLEAR SUSP SLOT %u", (saveDataMenuRow == 1) ? '>' : ' ',
          (unsigned)(saveDataSuspSlot + 1));
  VDP_drawTextBGFill(BG_A, buf, 6, 18, 28);

  VDP_setTextPalette((saveDataMenuRow == 2) ? PAL3 : PAL0);
  sprintf(buf, "%c WATCH REPLAY SLOT %u", (saveDataMenuRow == 2) ? '>' : ' ',
          (unsigned)(saveDataRplSlot + 1));
  VDP_drawTextBGFill(BG_A, buf, 6, 20, 28);

  VDP_setTextPalette((saveDataMenuRow == 3) ? PAL2 : PAL0);
  sprintf(buf, "%c RESET ALL DATA", (saveDataMenuRow == 3) ? '>' : ' ');
  VDP_drawTextBGFill(BG_A, buf, 6, 22, 28);

  if (saveDataConfirm) {
    VDP_setTextPalette(PAL2);
    VDP_drawTextBGFill(BG_A, "ERASE ALL DATA? A:YES B:NO", 6, 24, 28);
  } else {
    VDP_setTextPalette(PAL2);
    VDP_drawTextBGFill(BG_A, "U/D:ROW L/R:SLOT A:OK B:BK", 6, 24, 28);
  }
}

void render_init(void) {
  u8 i;
  u16 bgMax;

  VDP_setScreenWidth320();
  VDP_setScreenHeight224();
  VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_PLANE);
  VDP_setTextPriority(TRUE);
  VDP_loadFont(&ts_font, DMA);

  SPR_init();
  PAL_setColors(0, BLACK_PAL64, 64, CPU);
  VDP_setBackgroundColor(0);

  bgMax = img_bg_table.tileset->numTile;
  if (img_bg_title.tileset->numTile > bgMax)
    bgMax = img_bg_title.tileset->numTile;
  boardTilesBase = (u16)(TILE_USER_INDEX + bgMax);

  dialogTilesBase = (u16)(boardTilesBase + ts_board_cells.numTile);
  VDP_loadTileSet(&ts_dialog_box, dialogTilesBase, DMA);

  damaskTilesBase = (u16)(dialogTilesBase + ts_dialog_box.numTile);
  VDP_loadTileSet(&ts_damask, damaskTilesBase, DMA);

  scoreTilesBase = (u16)(damaskTilesBase + ts_damask.numTile);
  VDP_loadTileSet(&ts_scores, scoreTilesBase, DMA);
  scrollTilesBase = scoreTilesBase + ts_scores.numTile;
  VDP_loadTileSet(&ts_scrollbar, scrollTilesBase, DMA);
  portraitTilesBase = scrollTilesBase + ts_scrollbar.numTile;

  sprCursor =
      SPR_addSprite(&spr_cursor, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
  sprPlace =
      SPR_addSprite(&spr_disc_flip, 0, 0, TILE_ATTR(PAL2, FALSE, FALSE, FALSE));
  sprCoach = SPR_addSprite(&spr_fx, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
  sprShield =
      SPR_addSprite(&spr_shield, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
  for (i = 0; i < MAX_FX; i++) {
    sprFx[i] =
        SPR_addSprite(&spr_fx, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
    sprCrit[i] =
        SPR_addSprite(&spr_crit, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
    sprFirework[i] =
        SPR_addSprite(&spr_firework, 0, 0, TILE_ATTR(PAL2, TRUE, FALSE, FALSE));
  }
  for (i = 0; i < MAX_FLIPS; i++) {
    sprFlips[i] = SPR_addSprite(&spr_disc_flip, 0, 0,
                                TILE_ATTR(PAL2, FALSE, FALSE, FALSE));
  }
  hide_all_sprites();
}

static void smooth_fade_out(u16 frames) {
  PAL_fadeOutAll(frames, TRUE);
  while (PAL_isDoingFade()) {
    audio_update();
    SYS_doVBlankProcess();
  }
  PAL_setColors(0, BLACK_PAL64, 64, CPU);
}

static void smooth_fade_in(const u16 *targetPal, u16 frames) {
  PAL_fadeInAll(targetPal, frames, TRUE);
  while (PAL_isDoingFade()) {
    audio_update();
    SYS_doVBlankProcess();
  }
}

void render_frame(void) {
  animTick++;

  if (gGame.screen != lastScreen) {
    bool firstBoot = (lastScreen == (ScreenMode)255);
    bool doFadeOut =
        (!firstBoot) &&
        !((lastScreen == SMODE_PLAYING && gGame.screen == SMODE_PAUSED) ||
          (lastScreen == SMODE_PAUSED && gGame.screen == SMODE_PLAYING) ||
          (lastScreen == SMODE_PLAYING && gGame.screen == SMODE_GAMEOVER));
    bool doFadeIn = firstBoot || doFadeOut;
    ScreenMode prev = lastScreen;
    lastScreen = gGame.screen;
    menuDirty = TRUE;

    if (doFadeOut) {
      hide_all_sprites();
      SPR_update();
      smooth_fade_out(12);
    }
    if (doFadeIn) {
      suppressPalWrites = TRUE;
    }
    VDP_clearPlane(BG_A, TRUE);
    hudPortraitMapped = FALSE;

    if (gGame.screen == SMODE_SPLASH) {
      loadedHudRival = 255;
      splashTick = 0;
      VDP_clearPlane(BG_B, TRUE);
      hide_all_sprites();
    } else if (gGame.screen == SMODE_TITLE) {
      loadedHudRival = 255;
      render_apply_theme();
      VDP_drawImageEx(
          BG_B, &img_bg_title,
          TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0,
          FALSE, DMA);
      hide_all_sprites();
    } else if (gGame.screen == SMODE_VS || gGame.screen == SMODE_GALLERY ||
               gGame.screen == SMODE_JUKEBOX ||
               gGame.screen == SMODE_SAVEDATA) {
      loadedHudRival = 255;
      render_apply_theme();
      fill_damask_bg();
      hide_all_sprites();
    } else if (prev == SMODE_TITLE || prev == SMODE_VS ||
               prev == SMODE_GALLERY || prev == SMODE_JUKEBOX ||
               prev == SMODE_SAVEDATA || prev == (ScreenMode)255 ||
               gGame.screen == SMODE_REPLAY || prev == SMODE_GAMEOVER) {
      loadedHudRival = 255;
      render_apply_theme();
      VDP_drawImageEx(
          BG_B, &img_bg_table,
          TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0,
          FALSE, DMA);
      curScreenX = (s16)(16 + gGame.cursorCol * 24);
      curScreenY = (s16)(16 + gGame.cursorRow * 24);
      gGame.boardDirty = TRUE;
    } else {
      gGame.boardDirty = TRUE;
    }

    if (doFadeIn) {
      u16 fadePal[64];
      u8 k;
      const ThemeDef *t = themes_get(saveData.themeIndex);
      for (k = 0; k < 64; k++)
        fadePal[k] = t->pal[k];
      themes_apply_disc_skin(fadePal, saveData.discSkin);
      if (gGame.screen == SMODE_SPLASH) {
        for (k = 0; k < 64; k++)
          fadePal[k] = 0x0EEE;
        fadePal[13] = 0x0ACA;
        fadePal[14] = 0x0040;
        fadePal[15] = 0x0262;
        for (k = 0; k < 16; k++)
          fadePal[16 + k] = pal_splash_clover.data[k];
        fadePal[16] = 0x0EEE;
        draw_splash_screen();
      } else if (gGame.screen == SMODE_TITLE) {
        draw_title_menu();
        if (loadedHudRival < 5)
          for (k = 0; k < 13; k++)
            fadePal[48 + k] = PORT_SM_PAL[loadedHudRival]->data[k];
      } else if (gGame.screen == SMODE_VS) {
        u8 rIdx = (u8)(reversi_active_ai_level() - 1);
        draw_vs_screen();
        for (k = 0; k < 16; k++)
          fadePal[16 + k] = PORT_LG_PAL[rIdx]->data[k];
      } else if (gGame.screen == SMODE_GALLERY) {
        bool locked = (saveData.unlockedRivalsMask & (1U << galleryIdx)) == 0;
        draw_gallery_screen();
        for (k = 0; k < 16; k++)
          fadePal[16 + k] =
              locked ? (k ? 0x222 : 0x000) : PORT_LG_PAL[galleryIdx]->data[k];
      } else if (gGame.screen == SMODE_JUKEBOX) {
        draw_jukebox_screen();
      } else if (gGame.screen == SMODE_SAVEDATA) {
        draw_savedata_screen();
      } else {
        redraw_board();
        draw_hud();
        if (loadedHudRival < 5) {
          for (k = 0; k < 13; k++)
            fadePal[48 + k] = PORT_SM_PAL[loadedHudRival]->data[k];
        }
      }
      menuDirty = FALSE;
      audio_update();
      SYS_doVBlankProcess();
      audio_update();
      SYS_doVBlankProcess();
      suppressPalWrites = FALSE;
      smooth_fade_in(fadePal, 12);
    }
  }

  /* Board shake on big 5+ disc flips */
  if (gGame.shakeFrames > 0) {
    static const s16 shakeOff[8] = {2, -2, 2, -1, 1, -1, 1, 0};
    s16 off = shakeOff[gGame.shakeFrames & 7];
    VDP_setHorizontalScroll(BG_A, off);
    VDP_setHorizontalScroll(BG_B, off);
    VDP_setVerticalScroll(BG_A, (s16)(off >> 1));
    VDP_setVerticalScroll(BG_B, (s16)(off >> 1));
  } else {
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_B, 0);
  }

  if (gGame.screen == SMODE_SPLASH) {
    splashTick++;
    if (splashTick == 6) {
      audio_play_sfx(SFX_SPLASH, 0);
    }
    if (splashTick >= 6 && splashTick <= 46) {
      u16 pal1[16];
      s16 sweep = (s16)((splashTick - 6) / 6) - 1;
      u8 z;
      pal1[0] = 0x0EEE;
      for (z = 0; z < 5; z++) {
        u16 c0 = 0x0262, c1 = 0x02A6, c2 = 0x04CA;
        if ((s16)z == sweep) {
          c0 = 0x06C6;
          c1 = 0x0AEA;
          c2 = 0x0EEE;
        } else if ((s16)z == sweep - 1 || (s16)z == sweep + 1) {
          c0 = 0x0484;
          c1 = 0x06C6;
          c2 = 0x0AEA;
        }
        pal1[1 + z * 3] = c0;
        pal1[2 + z * 3] = c1;
        pal1[3 + z * 3] = c2;
      }
      PAL_setColors(16, pal1, 16, CPU);
    } else if (splashTick == 47) {
      PAL_setColors(16, pal_splash_clover.data, 16, CPU);
    }
    hide_all_sprites();
    SPR_update();
    return;
  }

  if (gGame.screen == SMODE_VS || gGame.screen == SMODE_GALLERY ||
      gGame.screen == SMODE_JUKEBOX || gGame.screen == SMODE_SAVEDATA) {
    if (menuDirty || gGame.screen == SMODE_JUKEBOX) {
      if (gGame.screen == SMODE_VS)
        draw_vs_screen();
      else if (gGame.screen == SMODE_GALLERY)
        draw_gallery_screen();
      else if (gGame.screen == SMODE_SAVEDATA)
        draw_savedata_screen();
      else
        draw_jukebox_screen();
      menuDirty = FALSE;
    }
    if (gGame.screen == SMODE_VS && (animTick & 15) == 0) {
      VDP_setTextPalette(PAL2);
      VDP_drawTextBGFill(BG_A,
                         ((animTick >> 4) & 1) == 0 ? "PRESS ANY BUTTON" : "",
                         12, 25, 16);
    }
    hide_all_sprites();
    SPR_update();
    return;
  }

  if (gGame.screen == SMODE_TITLE) {
    u16 cyc = animTick % 98;
    u8 fLeft = 0;
    u8 fRight;
    if (cyc < 36)
      fLeft = 0;
    else if (cyc < 49)
      fLeft = (u8)(cyc - 36);
    else if (cyc < 85)
      fLeft = 12;
    else
      fLeft = (u8)(97 - cyc);
    fRight = (u8)(12 - fLeft);

    if ((animTick & 31) == 0)
      PAL_setColor(11, (animTick & 32)
                           ? 0x08EF
                           : themes_get(saveData.themeIndex)->pal[11]);
    if (menuDirty) {
      draw_title_menu();
      menuDirty = FALSE;
    } else if (!gGame.setup && (animTick & 31) == 0) {
      draw_scroll_arrows();
    }
    hide_all_sprites();
    SPR_setPosition(sprFlips[0], 34, 28);
    SPR_setFrame(sprFlips[0], fLeft);
    SPR_setVisibility(sprFlips[0], VISIBLE);

    SPR_setPosition(sprFlips[1], 262, 28);
    SPR_setFrame(sprFlips[1], fRight);
    SPR_setVisibility(sprFlips[1], VISIBLE);

    SPR_update();
    return;
  }

  if (gGame.screen == SMODE_PLAYING && (animTick & 15) == 0)
    PAL_setColor(31, (animTick & 16)
                         ? 0x0EEE
                         : themes_get(saveData.themeIndex)->pal[31]);
  if (gGame.boardDirty) {
    redraw_board();
  }
  draw_hud();

  if (gGame.screen == SMODE_PAUSED) {
    if (menuDirty) {
      draw_pause_overlay();
      menuDirty = FALSE;
    }
    hide_all_sprites();
    SPR_update();
    return;
  }

  if (gGame.screen == SMODE_GAMEOVER) {
    u8 i;
    if (gGame.winCelebFrames > 0) {
      hide_all_sprites();
      for (i = 0; i < MAX_FX; i++) {
        if (gGame.fx[i].active) {
          s16 fxX = (s16)(16 + (gGame.fx[i].pos & 7) * 24);
          s16 fxY = (s16)(16 + (gGame.fx[i].pos >> 3) * 24);
          if (gGame.fx[i].kind == FX_FIREWORK) {
            SPR_setPosition(sprFirework[i], (s16)(fxX - 4), (s16)(fxY - 4));
            SPR_setFrame(sprFirework[i], gGame.fx[i].frame);
            SPR_setVisibility(sprFirework[i], VISIBLE);
          } else {
            SPR_setPosition(sprFx[i], fxX, fxY);
            SPR_setFrame(sprFx[i], gGame.fx[i].frame);
            SPR_setVisibility(sprFx[i], VISIBLE);
          }
        }
      }
      SPR_update();
      return;
    }
    if (menuDirty) {
      draw_gameover_overlay();
      menuDirty = FALSE;
    }
    hide_all_sprites();
    if (gGame.gameMode == GMODE_TOURNEY && gGame.winner == gGame.humanColor) {
      SPR_setPosition(sprFirework[0], 20, 14);
      SPR_setFrame(sprFirework[0], (animTick >> 2) & 7);
      SPR_setVisibility(sprFirework[0], VISIBLE);

      SPR_setPosition(sprFirework[1], 184, 14);
      SPR_setFrame(sprFirework[1], ((animTick >> 2) + 4) & 7);
      SPR_setVisibility(sprFirework[1], VISIBLE);
    }
    SPR_update();
    return;
  }

  if (gGame.screen == SMODE_REPLAY) {
    hide_all_sprites();
    if (gGame.replayAnalysisValid && gGame.replayBestMove < BOARD_SIZE) {
      SPR_setPosition(sprCoach, (s16)(16 + (gGame.replayBestMove & 7) * 24),
                      (s16)(16 + (gGame.replayBestMove >> 3) * 24));
      SPR_setFrame(sprCoach, (animTick >> 2) & 7);
      SPR_setVisibility(sprCoach, VISIBLE);
    }
    SPR_update();
    return;
  }

  /* SMODE_PLAYING */
  if (reversi_is_human_turn() && !gGame.animatingFlips) {
    s16 tx = (s16)(16 + gGame.cursorCol * 24);
    s16 ty = (s16)(16 + gGame.cursorRow * 24);
    s16 dx = (s16)(tx - curScreenX);
    s16 dy = (s16)(ty - curScreenY);
    u8 seq = (u8)((animTick >> 2) % 10);
    u8 cFrame = (seq <= 5) ? seq : (u8)(10 - seq);

    if (dx > 0)
      curScreenX += (s16)((dx + 3) >> 2);
    else if (dx < 0)
      curScreenX -= (s16)((-dx + 3) >> 2);
    if (dy > 0)
      curScreenY += (s16)((dy + 3) >> 2);
    else if (dy < 0)
      curScreenY -= (s16)((-dy + 3) >> 2);

    SPR_setPosition(sprCursor, curScreenX, curScreenY);
    SPR_setFrame(sprCursor, cFrame);
    SPR_setVisibility(sprCursor, VISIBLE);
  } else {
    SPR_setVisibility(sprCursor, HIDDEN);
  }

  if (gGame.placeAnim.active) {
    static const s8 dropOffset[4] = {6, 0, 2, 0};
    s16 px = (s16)(16 + (gGame.placeAnim.pos & 7) * 24);
    s16 py = (s16)(16 + (gGame.placeAnim.pos >> 3) * 24 -
                   dropOffset[gGame.placeAnim.step & 3]);
    SPR_setPosition(sprPlace, px, py);
    SPR_setFrame(sprPlace, (gGame.placeAnim.color == CELL_BLACK) ? 0 : 12);
    SPR_setVisibility(sprPlace, VISIBLE);
  } else {
    SPR_setVisibility(sprPlace, HIDDEN);
  }

  if (gGame.coachPos < BOARD_SIZE) {
    SPR_setPosition(sprCoach, (s16)(16 + (gGame.coachPos & 7) * 24),
                    (s16)(16 + (gGame.coachPos >> 3) * 24));
    SPR_setFrame(sprCoach, (animTick >> 2) & 7);
    SPR_setVisibility(sprCoach, VISIBLE);
  } else {
    SPR_setVisibility(sprCoach, HIDDEN);
  }

  if (gGame.gameMode == GMODE_ARCADE && gGame.shieldPos < BOARD_SIZE) {
    SPR_setPosition(sprShield, (s16)(16 + (gGame.shieldPos & 7) * 24),
                    (s16)(16 + (gGame.shieldPos >> 3) * 24));
    SPR_setFrame(sprShield, (animTick >> 2) & 7);
    SPR_setVisibility(sprShield, VISIBLE);
  } else {
    SPR_setVisibility(sprShield, HIDDEN);
  }

  {
    u8 i;
    for (i = 0; i < MAX_FX; i++) {
      SPR_setVisibility(sprFx[i], HIDDEN);
      SPR_setVisibility(sprCrit[i], HIDDEN);
      SPR_setVisibility(sprFirework[i], HIDDEN);
      if (gGame.fx[i].active) {
        s16 fxX = (s16)(16 + (gGame.fx[i].pos & 7) * 24);
        s16 fxY = (s16)(16 + (gGame.fx[i].pos >> 3) * 24);
        if (gGame.fx[i].kind == FX_CRIT) {
          SPR_setPosition(sprCrit[i], (s16)(fxX - 4), (s16)(fxY - 4));
          SPR_setFrame(sprCrit[i], gGame.fx[i].frame);
          SPR_setVisibility(sprCrit[i], VISIBLE);
        } else if (gGame.fx[i].kind == FX_FIREWORK) {
          SPR_setPosition(sprFirework[i], (s16)(fxX - 4), (s16)(fxY - 4));
          SPR_setFrame(sprFirework[i], gGame.fx[i].frame);
          SPR_setVisibility(sprFirework[i], VISIBLE);
        } else {
          SPR_setPosition(sprFx[i], fxX, fxY);
          SPR_setFrame(sprFx[i], gGame.fx[i].frame);
          SPR_setVisibility(sprFx[i], VISIBLE);
        }
      }
    }
    for (i = 0; i < MAX_FLIPS; i++) {
      const FlipAnim *f = &gGame.flips[i];
      if (f->active) {
        SPR_setPosition(sprFlips[i], (s16)(16 + (f->pos & 7) * 24),
                        (s16)(16 + (f->pos >> 3) * 24));
        SPR_setFrame(sprFlips[i], f->frame);
        SPR_setVisibility(sprFlips[i], VISIBLE);
      } else {
        SPR_setVisibility(sprFlips[i], HIDDEN);
      }
    }
  }

  SPR_update();
}
