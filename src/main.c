#include "audio.h"
#include "genesis.h"
#include "puzzles.h"
#include "render.h"
#include "reversi.h"
#include "save.h"
#include "themes.h"

#define TITLE_ITEMS 7
#define PAUSE_ITEMS 10

static u8 titleRow = 0;
static u8 pauseRow = 0;
static u8 galleryRow = 0;
static u8 jukeboxBgm = 0;
static u8 jukeboxSfx = 0;
static u8 saveDataRow = 0;
static u8 saveSuspSlot = 0;
static u8 saveRplSlot = 0;
static bool saveResetConfirm = FALSE;
static u8 dirRepeatDelay = 0;

static void init_mouse_support(void) {
  if (JOY_getPortType(PORT_1) == PORT_TYPE_MOUSE) {
    JOY_setSupport(PORT_1, JOY_SUPPORT_MOUSE);
    JOY_writeJoypadX(JOY_1, 16 + 3 * 24 + 12);
    JOY_writeJoypadY(JOY_1, 16 + 2 * 24 + 12);
  }
  if (JOY_getPortType(PORT_2) == PORT_TYPE_MOUSE) {
    JOY_setSupport(PORT_2, JOY_SUPPORT_MOUSE);
    JOY_writeJoypadX(JOY_2, 16 + 3 * 24 + 12);
    JOY_writeJoypadY(JOY_2, 16 + 2 * 24 + 12);
  }
}

static bool poll_mouse_board(u16 joy) {
  s16 mx, my;
  u8 col, row;
  if (JOY_getJoypadType(joy) != JOY_TYPE_MOUSE)
    return FALSE;
  mx = JOY_readJoypadX(joy);
  my = JOY_readJoypadY(joy);
  if (mx < 16) {
    mx = 16;
    JOY_writeJoypadX(joy, (u16)mx);
  } else if (mx > 207) {
    mx = 207;
    JOY_writeJoypadX(joy, (u16)mx);
  }
  if (my < 16) {
    my = 16;
    JOY_writeJoypadY(joy, (u16)my);
  } else if (my > 207) {
    my = 207;
    JOY_writeJoypadY(joy, (u16)my);
  }
  col = (u8)((mx - 16) / 24);
  row = (u8)((my - 16) / 24);
  if (col != gGame.cursorCol || row != gGame.cursorRow) {
    gGame.cursorCol = col;
    gGame.cursorRow = row;
    reversi_update_preview();
    audio_play_sfx(SFX_CURSOR, 0);
  }
  return TRUE;
}

static void toggle_sound(void) {
  saveData.soundEnabled = saveData.soundEnabled ? 0 : 1;
  audio_set_enabled(saveData.soundEnabled != 0);
  save_store();
  if (saveData.soundEnabled) {
    audio_set_bgm((gGame.screen == SMODE_TITLE)
                      ? BGM_TITLE
                      : audio_resolve_game_bgm(saveData.bgmIndex,
                                               reversi_active_ai_level()));
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void toggle_hints(void) {
  saveData.hintsEnabled = saveData.hintsEnabled ? 0 : 1;
  save_store();
  gGame.boardDirty = TRUE;
  audio_play_sfx(SFX_MENU, 0);
}

static void cycle_theme(s8 dir) {
  saveData.themeIndex =
      (u8)(((s8)saveData.themeIndex + NUM_THEMES + dir) % NUM_THEMES);
  save_store();
  render_apply_theme();
  audio_play_sfx(SFX_MENU, 0);
}

static void cycle_bgm(s8 dir) {
  saveData.bgmIndex =
      (u8)(((s8)saveData.bgmIndex + NUM_GAME_BGMS + dir) % NUM_GAME_BGMS);
  save_store();
  audio_set_bgm(
      audio_resolve_game_bgm(saveData.bgmIndex, reversi_active_ai_level()));
  audio_play_sfx(SFX_MENU, 0);
}

static void cycle_skin(s8 dir) {
  saveData.discSkin =
      (u8)(((s8)saveData.discSkin + NUM_DISC_SKINS + dir) % NUM_DISC_SKINS);
  save_store();
  render_apply_theme();
  audio_play_sfx(SFX_MENU, 0);
}

static void handle_splash(u16 just) {
  u16 skipMask = BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_X | BUTTON_Y |
                 BUTTON_Z | BUTTON_START;
  if (gGame.splashFrames <= (IS_PAL_SYSTEM ? 121 : 145) && (just & skipMask)) {
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
  }
}

static void start_challenge(void) {
  gGame.stage = gGame.challenge == CAMPAIGN ? gGame.chapter : 0;
  if (gGame.stage && !(saveData.unlockedRivalsMask & (1U << gGame.stage)))
    gGame.stage = gGame.chapter = 0;
  gGame.timeOpt = TIME_NONE;
  gGame.startOpt = START_STD;
  gGame.runFrames = (gGame.challenge == RUSH ? 180UL : 300UL) * reversi_fps();
  if (gGame.challenge == RUSH)
    gGame.puzzleIndex = 0;
  reversi_start_match();
}

static void toggle_speed(void) {
  saveData.fastFlips = !saveData.fastFlips;
  save_store();
  audio_play_sfx(SFX_MENU, 0);
}

static void handle_settings(u16 just) {
  if (!just)
    return;
  bool select = (just & (BUTTON_A | BUTTON_START)) != 0;
  if (gGame.confirmDefaults) {
    if (select) {
      save_default_settings();
      save_store();
      render_apply_theme();
      audio_set_enabled(TRUE);
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
    }
    gGame.confirmDefaults = FALSE;
  } else if ((just & BUTTON_B) || (select && titleRow == 7)) {
    gGame.setup = FALSE;
    titleRow = 0;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  } else if (just & (BUTTON_UP | BUTTON_DOWN)) {
    titleRow = (titleRow + ((just & BUTTON_UP) ? 7 : 1)) % 8;
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (select || (just & (BUTTON_LEFT | BUTTON_RIGHT))) {
    s8 dir = (just & BUTTON_LEFT) ? -1 : 1;
    switch (titleRow) {
    case 0:
      cycle_theme(dir);
      break;
    case 1:
      cycle_skin(dir);
      break;
    case 2:
      cycle_bgm(dir);
      break;
    case 3:
      toggle_sound();
      break;
    case 4:
      toggle_hints();
      break;
    case 5:
      toggle_speed();
      break;
    case 6:
      gGame.confirmDefaults = select;
      break;
    }
  }
  render_set_title_cursor(titleRow);
}

static void handle_title(u16 just) {
  static u16 idle;
  if (just || gGame.setup)
    idle = 0;
  if (gGame.setup && gGame.gameMode == GMODE_SETTINGS) {
    handle_settings(just);
    return;
  }
  if (!gGame.setup) {
    if (++idle >= 30 * reversi_fps()) {
      idle = 0;
      gGame.gameMode = GMODE_DEMO;
      gGame.challenge = STANDARD;
      reversi_start_match();
      return;
    }
    if (gGame.aiLevel == 5 && !saveData.tourneyCleared)
      gGame.aiLevel = 4;
    if (just & BUTTON_DIR) {
      s8 dir = (just & (BUTTON_UP | BUTTON_LEFT)) ? -1 : 1;
      u8 item = reversi_home_index();
      do {
        item = (item + HOME_COUNT + dir) % HOME_COUNT;
      } while (item == GMODE_CONTINUE && !save_has_suspend());
      if (item == HOME_SETTINGS || item <= GMODE_CONTINUE) {
        gGame.challenge = STANDARD;
        gGame.gameMode =
            item == HOME_SETTINGS ? GMODE_SETTINGS : (GameMode)item;
      } else {
        gGame.challenge = (Challenge)(item - GMODE_CONTINUE);
        gGame.gameMode =
            gGame.challenge == RUSH ? GMODE_PUZZLE
            : (gGame.challenge == CUSTOM || gGame.challenge == BOSS)
                ? GMODE_ARCADE
                : GMODE_1P;
      }
      audio_play_sfx(SFX_CURSOR, 0);
      render_set_title_cursor(0);
      return;
    }
    if (gGame.challenge == CAMPAIGN && (just & BUTTON_B)) {
      do {
        gGame.chapter = (gGame.chapter + 1) % 5;
      } while (!(saveData.unlockedRivalsMask & (1U << gGame.chapter)));
      render_set_title_cursor(0);
      return;
    }
    if (just & BUTTON_C) {
      toggle_speed();
      render_set_title_cursor(0);
      return;
    }
    if (gGame.gameMode == GMODE_SETTINGS &&
        (just & (BUTTON_A | BUTTON_START))) {
      gGame.setup = TRUE;
      titleRow = 0;
      render_set_title_cursor(titleRow);
      return;
    }
    if ((just & BUTTON_A) &&
        ((!gGame.challenge && gGame.gameMode <= GMODE_2P) ||
         gGame.challenge == CUSTOM)) {
      gGame.setup = TRUE;
      titleRow = 1;
      render_set_title_cursor(titleRow);
      return;
    }
  } else if (just & BUTTON_B) {
    gGame.setup = FALSE;
    titleRow = 0;
    render_set_title_cursor(0);
    return;
  }
  if (gGame.challenge == CUSTOM && gGame.setup &&
      (just & (BUTTON_LEFT | BUTTON_RIGHT)) &&
      (titleRow == 0 || titleRow == 2 || titleRow == 4)) {
    u8 delta = (just & BUTTON_RIGHT) ? 1 : 2;
    if (titleRow == 2)
      gGame.blocks = (gGame.blocks + 2 * delta) % 6;
    if (titleRow == 4)
      gGame.charges = 1 + (gGame.charges - 1 + delta) % 3;
    render_set_title_cursor(titleRow);
    return;
  }
  if (just & BUTTON_UP) {
    titleRow = (u8)((titleRow + TITLE_ITEMS - 1) % TITLE_ITEMS);
    render_set_title_cursor(titleRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_DOWN) {
    titleRow = (u8)((titleRow + 1) % TITLE_ITEMS);
    render_set_title_cursor(titleRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & (BUTTON_LEFT | BUTTON_RIGHT)) {
    s8 dir = (just & BUTTON_RIGHT) ? 1 : -1;
    switch (titleRow) {
    case 0: {
      u8 modeCount = save_has_suspend() ? 10 : 9;
      gGame.gameMode =
          (GameMode)(((s8)gGame.gameMode + modeCount + dir) % modeCount);
      audio_play_sfx(SFX_MENU, 0);
      break;
    }
    case 1:
      if (gGame.gameMode == GMODE_PUZZLE) {
        gGame.puzzleIndex =
            (u8)(((s8)gGame.puzzleIndex + NUM_PUZZLES + dir) % NUM_PUZZLES);
        audio_play_sfx(SFX_MENU, 0);
      } else if (gGame.gameMode == GMODE_TOURNEY) {
        gGame.tourneyStage = (u8)(((s8)gGame.tourneyStage + 4 + dir) % 4);
        audio_play_sfx(SFX_MENU, 0);
      } else if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_ARCADE) {
        u8 maxLvl = saveData.tourneyCleared ? 5 : 4;
        gGame.aiLevel =
            (u8)(1 + (((s8)gGame.aiLevel - 1 + maxLvl + dir) % maxLvl));
        audio_play_sfx(SFX_MENU, 0);
      } else {
        audio_play_sfx(SFX_CURSOR, 0);
      }
      break;
    case 2:
      if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_ARCADE ||
          gGame.gameMode == GMODE_2P) {
        gGame.humanColor =
            (gGame.humanColor == CELL_BLACK) ? CELL_WHITE : CELL_BLACK;
        audio_play_sfx(SFX_MENU, 0);
      } else {
        audio_play_sfx(SFX_CURSOR, 0);
      }
      break;
    case 3:
      if (gGame.gameMode == GMODE_ARCADE) {
        gGame.arcadeSkill =
            (ArcadeSkill)(((s8)gGame.arcadeSkill + 3 + dir) % 3);
        audio_play_sfx(SFX_MENU, 0);
      } else if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_2P ||
                 gGame.gameMode == GMODE_DEMO) {
        gGame.startOpt = (StartOption)(((s8)gGame.startOpt + 3 + dir) % 3);
        audio_play_sfx(SFX_MENU, 0);
      } else {
        audio_play_sfx(SFX_CURSOR, 0);
      }
      break;
    case 4:
      if (gGame.gameMode == GMODE_1P || gGame.gameMode == GMODE_TOURNEY ||
          gGame.gameMode == GMODE_ARCADE || gGame.gameMode == GMODE_2P) {
        gGame.timeOpt = (TimeOption)(((s8)gGame.timeOpt + 4 + dir) % 4);
        audio_play_sfx(SFX_MENU, 0);
      } else {
        audio_play_sfx(SFX_CURSOR, 0);
      }
      break;
    case 5:
      cycle_theme(dir);
      break;
    case 6:
      if (dir < 0)
        toggle_hints();
      else
        toggle_sound();
      break;
    }
    render_set_title_cursor(titleRow);
  } else if (just & BUTTON_X) {
    toggle_sound();
    render_set_title_cursor(titleRow);
  } else if (just & BUTTON_Z) {
    toggle_hints();
    render_set_title_cursor(titleRow);
  } else if (just & BUTTON_MODE) {
    cycle_theme(1);
    render_set_title_cursor(titleRow);
  } else if (just & (BUTTON_A | BUTTON_START)) {
    gGame.setup = FALSE;
    titleRow = 0;
    render_set_title_cursor(0);
    if (gGame.challenge) {
      render_set_replay_saved(FALSE);
      start_challenge();
    } else if (gGame.gameMode == GMODE_CONTINUE) {
      if (!reversi_resume_match()) {
        gGame.gameMode = GMODE_1P;
        render_set_title_cursor(titleRow);
        audio_play_sfx(SFX_INVALID, 0);
      }
    } else if (gGame.gameMode == GMODE_GALLERY) {
      galleryRow = 0;
      render_set_gallery_index(galleryRow);
      gGame.screen = SMODE_GALLERY;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
    } else if (gGame.gameMode == GMODE_JUKEBOX) {
      jukeboxBgm = 0;
      jukeboxSfx = 0;
      render_set_jukebox_state(jukeboxBgm, jukeboxSfx);
      gGame.screen = SMODE_JUKEBOX;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
    } else if (gGame.gameMode == GMODE_SAVEDATA) {
      saveDataRow = 0;
      saveSuspSlot = save_suspend_active_slot();
      saveRplSlot = 0;
      saveResetConfirm = FALSE;
      render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot,
                                saveResetConfirm);
      gGame.screen = SMODE_SAVEDATA;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
    } else {
      render_set_replay_saved(FALSE);
      reversi_start_match();
    }
  }
}

static void handle_playing(u16 curr, u16 just) {
  if (just & BUTTON_START) {
    if (gGame.gameMode == GMODE_DEMO) {
      gGame.screen = SMODE_TITLE;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
      return;
    }
    pauseRow = 0;
    render_set_pause_cursor(pauseRow);
    gGame.screen = SMODE_PAUSED;
    audio_play_sfx(SFX_MENU, 0);
    return;
  }

  if (gGame.gameMode == GMODE_DEMO) {
    if (just &
        (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_X | BUTTON_Y | BUTTON_Z)) {
      gGame.screen = SMODE_TITLE;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
    }
    return;
  }

  if (just & (BUTTON_B | BUTTON_Y)) {
    reversi_undo();
    return;
  }

  if (just & BUTTON_X) {
    reversi_request_coach();
    return;
  }

  if (just & BUTTON_Z) {
    toggle_hints();
    return;
  }

  if (just & BUTTON_MODE) {
    cycle_theme(1);
    return;
  }

  if (just & BUTTON_C) {
    if (gGame.gameMode == GMODE_ARCADE) {
      reversi_use_skill();
    } else {
      reversi_request_coach();
    }
    return;
  }

  if (just & BUTTON_A) {
    u8 pos = (u8)((gGame.cursorRow << 3) | gGame.cursorCol);
    reversi_try_human_move(pos);
    return;
  }

  if (just & BUTTON_DIR) {
    dirRepeatDelay = 14;
  } else if (curr & BUTTON_DIR) {
    if (dirRepeatDelay > 0) {
      dirRepeatDelay--;
      curr &= (u16)(~BUTTON_DIR);
    } else {
      dirRepeatDelay = 5;
    }
  }

  {
    u16 moveMask = (just & BUTTON_DIR)
                       ? (just & BUTTON_DIR)
                       : ((dirRepeatDelay == 5) ? (curr & BUTTON_DIR) : 0);
    if (moveMask) {
      if (moveMask & BUTTON_UP)
        gGame.cursorRow = (u8)((gGame.cursorRow + 7) & 7);
      if (moveMask & BUTTON_DOWN)
        gGame.cursorRow = (u8)((gGame.cursorRow + 1) & 7);
      if (moveMask & BUTTON_LEFT)
        gGame.cursorCol = (u8)((gGame.cursorCol + 7) & 7);
      if (moveMask & BUTTON_RIGHT)
        gGame.cursorCol = (u8)((gGame.cursorCol + 1) & 7);
      reversi_update_preview();
      audio_play_sfx(SFX_CURSOR, 0);
    }
  }
}

static void handle_paused(u16 just) {
  if (just & (BUTTON_START | BUTTON_B)) {
    gGame.screen = SMODE_PLAYING;
    gGame.boardDirty = TRUE;
    audio_play_sfx(SFX_MENU, 0);
    return;
  }

  if (just & BUTTON_UP) {
    pauseRow = (u8)((pauseRow + PAUSE_ITEMS - 1) % PAUSE_ITEMS);
    render_set_pause_cursor(pauseRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_DOWN) {
    pauseRow = (u8)((pauseRow + 1) % PAUSE_ITEMS);
    render_set_pause_cursor(pauseRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & (BUTTON_A | BUTTON_C | BUTTON_LEFT | BUTTON_RIGHT)) {
    bool confirm = (just & (BUTTON_A | BUTTON_C)) != 0;
    s8 dir = (just & BUTTON_LEFT) ? -1 : 1;
    if (!confirm && (pauseRow < 3 || pauseRow > 7)) {
      return;
    }
    switch (pauseRow) {
    case 0:
      gGame.screen = SMODE_PLAYING;
      gGame.boardDirty = TRUE;
      audio_play_sfx(SFX_MENU, 0);
      break;
    case 1:
      if (gGame.gameMode == GMODE_PUZZLE) {
        reversi_start_match();
      } else if (gGame.gameMode == GMODE_ARCADE) {
        gGame.screen = SMODE_PLAYING;
        gGame.boardDirty = TRUE;
        reversi_use_skill();
      } else {
        gGame.screen = SMODE_PLAYING;
        gGame.boardDirty = TRUE;
        reversi_undo();
      }
      break;
    case 2:
      gGame.screen = SMODE_PLAYING;
      gGame.boardDirty = TRUE;
      reversi_request_coach();
      break;
    case 3:
      cycle_theme(dir);
      render_set_pause_cursor(pauseRow);
      break;
    case 4:
      cycle_bgm(dir);
      render_set_pause_cursor(pauseRow);
      break;
    case 5:
      cycle_skin(dir);
      render_set_pause_cursor(pauseRow);
      break;
    case 6:
      toggle_hints();
      render_set_pause_cursor(pauseRow);
      break;
    case 7:
      toggle_sound();
      render_set_pause_cursor(pauseRow);
      break;
    case 8:
      if (!reversi_suspend_match()) {
        audio_play_sfx(SFX_INVALID, 0);
      }
      break;
    case 9:
      gGame.screen = SMODE_TITLE;
      audio_set_bgm(BGM_TITLE);
      audio_play_sfx(SFX_MENU, 0);
      break;
    }
  }
}

static void handle_gameover(u16 just) {
  if (gGame.winCelebFrames > 0) {
    if (just & BUTTON_ALL)
      gGame.winCelebFrames = 0;
    return;
  }
  if (just & (BUTTON_A | BUTTON_START)) {
    if (gGame.challenge) {
      render_set_replay_saved(FALSE);
      if (gGame.winner == gGame.humanColor &&
          ((gGame.challenge == CAMPAIGN && gGame.stage < 4) ||
           gGame.challenge == SURVIVAL)) {
        gGame.stage++;
        reversi_start_match();
      } else if (gGame.challenge == CAMPAIGN &&
                 gGame.winner != gGame.humanColor)
        reversi_start_match();
      else if (gGame.challenge == PRACTICE) {
        gGame.screen = SMODE_TITLE;
        audio_set_bgm(BGM_TITLE);
      } else {
        if (gGame.challenge == CAMPAIGN)
          gGame.chapter = 0;
        start_challenge();
      }
      return;
    }
    if (gGame.gameMode == GMODE_PUZZLE && gGame.puzzleSolved) {
      gGame.puzzleIndex = (u8)((gGame.puzzleIndex + 1) % NUM_PUZZLES);
    } else if (gGame.gameMode == GMODE_TOURNEY &&
               gGame.winner == gGame.humanColor && gGame.tourneyStage < 3) {
      gGame.tourneyStage++;
    }
    render_set_replay_saved(FALSE);
    reversi_start_match();
  } else if ((just & (BUTTON_DOWN | BUTTON_Y)) && gGame.historyLen > 0) {
    if (reversi_save_replay_bookmark(NULL)) {
      render_set_replay_saved(TRUE);
    }
  } else if ((just & BUTTON_C) && gGame.historyLen > 0) {
    reversi_start_replay();
  } else if (just & BUTTON_B) {
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void handle_vs(u16 just) {
  u16 skipMask = BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_X | BUTTON_Y |
                 BUTTON_Z | BUTTON_START;
  if (gGame.vsFrames <= (IS_PAL_SYSTEM ? 158 : 190) && (just & skipMask)) {
    reversi_begin_from_vs();
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void handle_gallery(u16 just) {
  if (just & BUTTON_LEFT) {
    galleryRow = (u8)((galleryRow + 4) % 5);
    render_set_gallery_index(galleryRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_RIGHT) {
    galleryRow = (u8)((galleryRow + 1) % 5);
    render_set_gallery_index(galleryRow);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_A) {
    audio_play_sfx((saveData.unlockedRivalsMask & (1U << galleryRow))
                       ? SFX_CORNER
                       : SFX_INVALID,
                   0);
  } else if (just & (BUTTON_B | BUTTON_START)) {
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void handle_jukebox(u16 just) {
  static const BgmTrack JB_BGMS[8] = {
      BGM_TITLE,      BGM_GAME_ZEN, BGM_GAME_BOSSA, BGM_GAME_SWING,
      BGM_GAME_BLITZ, BGM_HURRY,    BGM_RIVAL_NYX,  BGM_RIVAL_BOSS};
  static const SoundEffect JB_SFXS[13] = {
      SFX_CURSOR,  SFX_PLACE, SFX_FLIP,  SFX_CORNER, SFX_COACH,
      SFX_INVALID, SFX_PASS,  SFX_UNDO,  SFX_HURRY,  SFX_WIN,
      SFX_LOSE,    SFX_MENU,  SFX_SPLASH};
  if (just & (BUTTON_LEFT | BUTTON_RIGHT | BUTTON_X | BUTTON_Y)) {
    s8 dir = (just & (BUTTON_RIGHT | BUTTON_X)) ? 1 : -1;
    jukeboxBgm = (u8)(((s8)jukeboxBgm + 8 + dir) % 8);
    render_set_jukebox_state(jukeboxBgm, jukeboxSfx);
    audio_set_bgm(JB_BGMS[jukeboxBgm]);
  } else if (just & (BUTTON_UP | BUTTON_DOWN)) {
    s8 dir = (just & BUTTON_DOWN) ? 1 : -1;
    jukeboxSfx = (u8)(((s8)jukeboxSfx + 13 + dir) % 13);
    render_set_jukebox_state(jukeboxBgm, jukeboxSfx);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_A) {
    audio_play_sfx(JB_SFXS[jukeboxSfx], 3);
  } else if (just & (BUTTON_C | BUTTON_Z)) {
    audio_set_bgm(BGM_NONE);
  } else if (just & (BUTTON_B | BUTTON_START)) {
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void handle_replay(u16 just) {
  if (just & BUTTON_UP)
    reversi_retry();
  else if (just & BUTTON_LEFT) {
    gGame.replayAuto = FALSE;
    reversi_replay_step(-1);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_RIGHT) {
    gGame.replayAuto = FALSE;
    reversi_replay_step(1);
    audio_play_sfx(SFX_PLACE, 0);
  } else if (just & BUTTON_Y) {
    gGame.replayAuto = FALSE;
    reversi_replay_step(-5);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_C) {
    reversi_analyze_replay_move();
  } else if (just & BUTTON_MODE) {
    gGame.replayAuto = FALSE;
    reversi_replay_step(5);
    audio_play_sfx(SFX_PLACE, 0);
  } else if (just & BUTTON_X) {
    gGame.replayAuto = FALSE;
    reversi_replay_step((s8)(-((s16)gGame.replayIndex)));
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_Z) {
    gGame.replayAuto = FALSE;
    reversi_replay_step((s8)(gGame.historyLen - gGame.replayIndex));
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_A) {
    gGame.replayAuto = !gGame.replayAuto;
    audio_play_sfx(SFX_MENU, 0);
  } else if (just & (BUTTON_B | BUTTON_START)) {
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  }
}

static void handle_savedata(u16 just) {
  if (saveResetConfirm) {
    if (just & BUTTON_A) {
      save_reset_all();
      if (gGame.aiLevel > 4)
        gGame.aiLevel = 4;
      audio_set_enabled(TRUE);
      render_apply_theme();
      audio_set_bgm(BGM_TITLE);
      saveResetConfirm = FALSE;
      render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, FALSE);
      audio_play_sfx(SFX_UNDO, 0);
    } else if (just & (BUTTON_B | BUTTON_START)) {
      saveResetConfirm = FALSE;
      render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, FALSE);
      audio_play_sfx(SFX_CURSOR, 0);
    }
    return;
  }

  if (just & BUTTON_UP) {
    saveDataRow = (u8)((saveDataRow + 3) % 4);
    render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, FALSE);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_DOWN) {
    saveDataRow = (u8)((saveDataRow + 1) % 4);
    render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, FALSE);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & (BUTTON_LEFT | BUTTON_RIGHT)) {
    s8 dir = (just & BUTTON_RIGHT) ? 1 : -1;
    if (saveDataRow <= 1) {
      saveSuspSlot = (u8)(((s8)saveSuspSlot + NUM_SUSPEND_SLOTS + dir) %
                          NUM_SUSPEND_SLOTS);
    } else if (saveDataRow == 2) {
      saveRplSlot =
          (u8)(((s8)saveRplSlot + NUM_REPLAY_SLOTS + dir) % NUM_REPLAY_SLOTS);
    }
    render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, FALSE);
    audio_play_sfx(SFX_CURSOR, 0);
  } else if (just & BUTTON_A) {
    if (saveDataRow == 0) {
      if (!reversi_resume_match_slot(saveSuspSlot))
        audio_play_sfx(SFX_INVALID, 0);
    } else if (saveDataRow == 1) {
      if (save_has_suspend_slot(saveSuspSlot)) {
        save_suspend_clear_slot(saveSuspSlot);
        if (gGame.gameMode == GMODE_CONTINUE && !save_has_suspend())
          gGame.gameMode = GMODE_1P;
        render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot,
                                  FALSE);
        audio_play_sfx(SFX_UNDO, 0);
      } else {
        audio_play_sfx(SFX_INVALID, 0);
      }
    } else if (saveDataRow == 2) {
      if (!reversi_load_replay_bookmark(saveRplSlot))
        audio_play_sfx(SFX_INVALID, 0);
    } else {
      saveResetConfirm = TRUE;
      render_set_savedata_state(saveDataRow, saveSuspSlot, saveRplSlot, TRUE);
      audio_play_sfx(SFX_MENU, 0);
    }
  } else if (just & (BUTTON_B | BUTTON_START)) {
    if (gGame.gameMode == GMODE_CONTINUE && !save_has_suspend())
      gGame.gameMode = GMODE_1P;
    gGame.screen = SMODE_TITLE;
    audio_set_bgm(BGM_TITLE);
    audio_play_sfx(SFX_MENU, 0);
  }
}

int main(bool hardReset) {
  u16 prevJoy = 0;

  (void)hardReset;

  JOY_init();
  init_mouse_support();
  save_load();
  audio_init();
  audio_set_enabled(TRUE);
  reversi_init();
  render_init();
  audio_set_bgm(BGM_NONE);

  while (TRUE) {
    bool wasSplash = gGame.screen == SMODE_SPLASH;
    u16 curr1 = JOY_readJoypad(JOY_1);
    u16 curr2 = JOY_readJoypad(JOY_2);
    u16 curr = curr1;
    if (gGame.screen == SMODE_PLAYING && gGame.gameMode == GMODE_2P &&
        gGame.currentPlayer == CELL_WHITE) {
      curr = curr1 | curr2;
    }
    if (gGame.screen == SMODE_PLAYING && reversi_is_human_turn()) {
      u16 mouseJoy =
          (gGame.gameMode == GMODE_2P && gGame.currentPlayer == CELL_WHITE &&
           JOY_getJoypadType(JOY_2) == JOY_TYPE_MOUSE)
              ? JOY_2
              : JOY_1;
      if (poll_mouse_board(mouseJoy)) {
        curr &= (u16)(~BUTTON_DIR);
      }
    }
    {
      u16 just = curr & (u16)(~prevJoy);
      prevJoy = curr;

      switch (gGame.screen) {
      case SMODE_SPLASH:
        handle_splash(just);
        break;
      case SMODE_TITLE:
        handle_title(just);
        break;
      case SMODE_VS:
        handle_vs(just);
        break;
      case SMODE_PLAYING:
        handle_playing(curr, just);
        break;
      case SMODE_PAUSED:
        handle_paused(just);
        break;
      case SMODE_GAMEOVER:
        handle_gameover(just);
        break;
      case SMODE_REPLAY:
        handle_replay(just);
        break;
      case SMODE_GALLERY:
        handle_gallery(just);
        break;
      case SMODE_JUKEBOX:
        handle_jukebox(just);
        break;
      case SMODE_SAVEDATA:
        handle_savedata(just);
        break;
      }
    }

    if (gGame.screen == SMODE_TITLE && gGame.challenge == PRACTICE)
      gGame.challenge = STANDARD;
    reversi_step();
    // The startup chime plays even when the saved sound setting is off.
    if (wasSplash && gGame.screen != SMODE_SPLASH)
      audio_set_enabled(saveData.soundEnabled != 0);
    audio_update();
    render_frame();
    SYS_doVBlankProcess();
  }

  return 0;
}
