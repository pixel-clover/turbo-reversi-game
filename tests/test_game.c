#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "audio.h"
#include "puzzles.h"
#include "reversi.h"
#include "save.h"
#include "sram.h"
#include "themes.h"
#include "version.h"

/* --- SGDK / audio mocks for host testing --- */

static u8 mockSram[8192];
bool testIsPal = FALSE;

void test_sram_reset(void) { memset(mockSram, 0xFF, sizeof(mockSram)); }

void SRAM_enable(void) {}
void SRAM_enableRO(void) {}
void SRAM_disable(void) {}

u8 SRAM_readByte(u32 offset) {
  if (offset >= sizeof(mockSram))
    return 0xFF;
  return mockSram[offset];
}

void SRAM_writeByte(u32 offset, u8 val) {
  if (offset < sizeof(mockSram))
    mockSram[offset] = val;
}

void audio_set_bgm(BgmTrack track) { (void)track; }
void audio_play_sfx(SoundEffect sfx, u8 param) {
  (void)sfx;
  (void)param;
}
BgmTrack audio_game_bgm_track(u8 bgmIndex) {
  (void)bgmIndex;
  return BGM_GAME_ZEN;
}
BgmTrack audio_rival_bgm_track(u8 aiLevel) {
  (void)aiLevel;
  return BGM_GAME_BOSSA;
}
BgmTrack audio_resolve_game_bgm(u8 bgmIndex, u8 aiLevel) {
  (void)bgmIndex;
  (void)aiLevel;
  return BGM_GAME_ZEN;
}

/* --- Test harness --- */

static int testsRun = 0;
static int testsFailed = 0;

#define ASSERT_TRUE(cond)                                                      \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      testsFailed++;                                                           \
      return;                                                                  \
    }                                                                          \
  } while (0)

#define RUN_TEST(fn)                                                           \
  do {                                                                         \
    int before = testsFailed;                                                  \
    testsRun++;                                                                \
    fn();                                                                      \
    if (testsFailed == before)                                                 \
      printf("  PASS %s\n", #fn);                                              \
  } while (0)

static void step_until_idle(void) {
  int ticks = 0;
  while (ticks < 300 &&
         (gGame.animatingFlips ||
          (gGame.screen == SMODE_PLAYING && !reversi_is_human_turn()))) {
    reversi_step();
    ticks++;
  }
}

static u8 first_legal_move(void) {
  u8 i;
  for (i = 0; i < BOARD_SIZE; i++) {
    if (gGame.legalMask[i])
      return i;
  }
  return 255;
}

/* --- Unit and regression tests --- */

static void test_xot_openings_all_legal(void) {
  u8 seed;
  for (seed = 0; seed < 8; seed++) {
    test_sram_reset();
    save_load();
    reversi_init();
    gGame.gameMode = GMODE_1P;
    gGame.aiLevel = 2;
    gGame.humanColor = CELL_BLACK;
    gGame.startOpt = START_XOT;
    gGame.timeOpt = TIME_NONE;
    gGame.rngSeed = seed;

    reversi_start_match();
    reversi_begin_from_vs();

    ASSERT_TRUE(gGame.countBlack + gGame.countWhite == 8);
    ASSERT_TRUE(gGame.currentPlayer == CELL_BLACK);
    ASSERT_TRUE(gGame.legalCount > 0);
  }
}

static void test_pgoal_win_puzzles_solvable(void) {
  /* Puzzle 3 (ENDGAME 1): B:G8 (62) -> W:H8 (63), Black wins */
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 3;
  reversi_start_match();
  reversi_begin_from_vs();

  ASSERT_TRUE(reversi_try_human_move(7 * 8 + 6));
  step_until_idle();
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER);
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);
  ASSERT_TRUE(gGame.winner == CELL_BLACK);

  /* Puzzle 11 (FINAL TEST): B:D8 (59) -> W:E8 (60), Black wins */
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 11;
  reversi_start_match();
  reversi_begin_from_vs();

  ASSERT_TRUE(reversi_try_human_move(7 * 8 + 3));
  step_until_idle();
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER);
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);
  ASSERT_TRUE(gGame.winner == CELL_BLACK);

  /* Puzzle 0 (CORNER TRAP): non-corner move must fail */
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 0;
  reversi_start_match();
  reversi_begin_from_vs();

  {
    u8 i;
    u8 nonCorner = 255;
    for (i = 0; i < BOARD_SIZE; i++) {
      if (gGame.legalMask[i] && i != 0 && i != 7 && i != 56 && i != 63) {
        nonCorner = i;
        break;
      }
    }
    ASSERT_TRUE(nonCorner < BOARD_SIZE);
    ASSERT_TRUE(reversi_try_human_move(nonCorner));
    step_until_idle();
    ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER);
    ASSERT_TRUE(gGame.puzzleSolved == FALSE);
  }
}

static void test_all_puzzles_have_legal_moves(void) {
  u8 i;
  u8 board[BOARD_SIZE];
  for (i = 0; i < NUM_PUZZLES; i++) {
    puzzles_unpack(i, board);
    ASSERT_TRUE(reversi_count_legal(board, CELL_BLACK, NULL) > 0);
  }
}

static void test_arcade_undo_restores_skill_and_shield(void) {
  u8 mv;
  u8 i;
  u8 blackSq = 255;

  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_ARCADE;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_NONE;
  gGame.arcadeSkill = SKILL_SHIELD;
  reversi_start_match();
  reversi_begin_from_vs();

  mv = first_legal_move();
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();
  ASSERT_TRUE(gGame.screen == SMODE_PLAYING);
  ASSERT_TRUE(reversi_is_human_turn());

  for (i = 0; i < BOARD_SIZE; i++) {
    if (gGame.board[i] == CELL_BLACK) {
      blackSq = i;
      break;
    }
  }
  ASSERT_TRUE(blackSq < BOARD_SIZE);
  gGame.cursorRow = (u8)(blackSq >> 3);
  gGame.cursorCol = (u8)(blackSq & 7);

  ASSERT_TRUE(reversi_use_skill());
  ASSERT_TRUE(gGame.skillUsed == TRUE);
  ASSERT_TRUE(gGame.shieldPos == blackSq);

  ASSERT_TRUE(reversi_undo());
  ASSERT_TRUE(gGame.historyLen == 0 && gGame.bestFlipMove == 0 &&
              gGame.bestFlipCount == 0);
  ASSERT_TRUE(gGame.skillUsed == FALSE);
  ASSERT_TRUE(gGame.shieldPos == 255);
}

static void test_replay_clears_active_shield(void) {
  u8 mv;
  u8 i;
  u8 blackSq = 255;

  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_ARCADE;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_NONE;
  gGame.arcadeSkill = SKILL_SHIELD;
  reversi_start_match();
  reversi_begin_from_vs();

  mv = first_legal_move();
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();

  for (i = 0; i < BOARD_SIZE; i++) {
    if (gGame.board[i] == CELL_BLACK) {
      blackSq = i;
      break;
    }
  }
  ASSERT_TRUE(blackSq < BOARD_SIZE);
  gGame.cursorRow = (u8)(blackSq >> 3);
  gGame.cursorCol = (u8)(blackSq & 7);
  ASSERT_TRUE(reversi_use_skill());
  ASSERT_TRUE(gGame.shieldPos == blackSq);

  reversi_start_replay();
  ASSERT_TRUE(gGame.screen == SMODE_REPLAY);
  ASSERT_TRUE(gGame.shieldPos == 255);
  ASSERT_TRUE(gGame.shieldOwner == CELL_EMPTY);
}

static void test_sram_suspend_loads_without_rev4(void) {
  u8 mv;
  u16 blk, wht;

  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_1P;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_NONE;
  reversi_start_match();
  reversi_begin_from_vs();

  mv = first_legal_move();
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();
  blk = gGame.countBlack;
  wht = gGame.countWhite;

  ASSERT_TRUE(reversi_suspend_match());

  /* Simulate cold boot with blank offset 0 (no REV4 header) */
  save_load();
  ASSERT_TRUE(save_has_suspend() == TRUE);
  ASSERT_TRUE(reversi_resume_match() == TRUE);
  ASSERT_TRUE(gGame.countBlack == blk);
  ASSERT_TRUE(gGame.countWhite == wht);
}

static void test_win_streak_saturates_at_255(void) {
  test_sram_reset();
  save_load();
  saveData.winStreak = 255;
  saveData.bestStreak = 255;
  save_record_match(1, 1);
  ASSERT_TRUE(saveData.winStreak == 255);
  ASSERT_TRUE(saveData.bestStreak == 255);
}

static void test_ai_book_and_nonstandard_guard(void) {
  u8 board[BOARD_SIZE];
  u8 hist[1] = {19}; /* D3 */
  u32 seed = 1;
  u8 mv;

  /* Standard 1-move position (after D3) */
  memset(board, CELL_EMPTY, sizeof(board));
  board[27] = CELL_BLACK;
  board[28] = CELL_BLACK;
  board[35] = CELL_BLACK;
  board[36] = CELL_WHITE;
  board[19] = CELL_BLACK;
  mv = ai_choose_move(board, CELL_WHITE, 3, hist, 1, &seed);
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv, CELL_WHITE, NULL) > 0);

  /* Board with CELL_BLOCKED must still return a legal move */
  board[0] = CELL_BLOCKED;
  mv = ai_choose_move(board, CELL_WHITE, 3, hist, 1, &seed);
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv, CELL_WHITE, NULL) > 0);

  /* Non-standard disc count (discs != 4 + histLen) */
  board[0] = CELL_EMPTY;
  board[8] = CELL_WHITE;
  mv = ai_choose_move(board, CELL_WHITE, 3, hist, 1, &seed);
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv, CELL_WHITE, NULL) > 0);
}

static void test_ai_search_with_blocked_squares(void) {
  static const u8 board[BOARD_SIZE] = {
      1, 2, 0, 0, 0, 0, 0, 0, 1, 2, 3, 2, 2, 0, 0, 0, 1, 2, 2, 2, 2, 0,
      0, 0, 0, 2, 2, 2, 2, 0, 0, 0, 1, 2, 1, 2, 2, 0, 0, 0, 0, 1, 1, 0,
      0, 0, 0, 0, 2, 0, 1, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  s16 played, best;
  u32 seed = 55;
  gGame.shieldPos = 255;
  ASSERT_TRUE(ai_analyze_position(board, CELL_BLACK, 2, &played, &best) == 21);
  ASSERT_TRUE(played == 40 && best == 184);
  ASSERT_TRUE(ai_choose_move(board, CELL_BLACK, 5, NULL, 0, &seed) == 4);
}

static void test_ai_handles_more_than_32_legal_moves(void) {
  static const u8 highMobBoard[BOARD_SIZE] = {
      0, 0, 0, 1, 0, 0, 2, 1, 0, 2, 1, 2, 0, 0, 0, 2, 0, 2, 1, 0, 1, 2,
      0, 0, 0, 1, 1, 0, 2, 1, 0, 0, 1, 2, 0, 2, 0, 1, 2, 0, 0, 0, 1, 1,
      0, 1, 1, 0, 0, 2, 2, 1, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  u8 moves[BOARD_SIZE];
  u8 cnt = reversi_count_legal(highMobBoard, CELL_BLACK, moves);
  u32 seed = 42;
  u8 mv;

  ASSERT_TRUE(cnt > 32);
  mv = ai_choose_move(highMobBoard, CELL_BLACK, 3, NULL, 0, &seed);
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(highMobBoard, mv, CELL_BLACK, NULL) > 0);
}

static void test_text_width_invariants(void) {
  u8 lvl, mood;
  for (lvl = 1; lvl <= 5; lvl++) {
    ASSERT_TRUE(strlen(ai_hud_name(lvl)) <= 11);
    ASSERT_TRUE(strlen(ai_title_name(lvl)) <= 16);
    ASSERT_TRUE(strlen(ai_vs_quote(lvl)) <= 24);
    for (mood = 0; mood < 4; mood++) {
      ASSERT_TRUE(strlen(ai_mood_quip(lvl, mood)) <= 10);
    }
  }
}

static void test_pal_50hz_timing(void) {
  u32 i;
  test_sram_reset();
  save_load();

  testIsPal = TRUE;
  reversi_init();
  ASSERT_TRUE(reversi_fps() == 50);

  gGame.gameMode = GMODE_1P;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_5MIN;
  reversi_start_match();
  reversi_begin_from_vs();

  ASSERT_TRUE(gGame.timeFrames[CELL_BLACK] == 5UL * 60UL * 50UL);
  ASSERT_TRUE(gGame.timeFrames[CELL_WHITE] == 5UL * 60UL * 50UL);

  /* Advance down to 30 * 50 + 1 frames; hurry must not fire early */
  gGame.timeFrames[CELL_BLACK] = 30UL * 50UL + 1UL;
  reversi_step();
  ASSERT_TRUE(gGame.timeFrames[CELL_BLACK] == 30UL * 50UL);
  ASSERT_TRUE(gGame.hurryPlayed[CELL_BLACK] == TRUE);

  /* Verify 1-second decrement matches 50 frames */
  for (i = 0; i < 50; i++)
    reversi_step();
  ASSERT_TRUE(gGame.timeFrames[CELL_BLACK] == 29UL * 50UL);

  testIsPal = FALSE;
}

static void test_opening_book_diversity_and_legality(void) {
  u8 board[BOARD_SIZE];
  u8 hist1[1] = {19};         /* D3 */
  u8 hist2[2] = {19, 34};     /* D3, C5 */
  u8 hist3[3] = {19, 34, 45}; /* D3, C5, F6 */
  u8 seen1[BOARD_SIZE];
  u8 distinct1 = 0;
  u32 s;

  memset(seen1, 0, sizeof(seen1));

  /* Standard 1-move position (after D3) */
  memset(board, CELL_EMPTY, sizeof(board));
  board[27] = CELL_BLACK;
  board[28] = CELL_BLACK;
  board[35] = CELL_BLACK;
  board[36] = CELL_WHITE;
  board[19] = CELL_BLACK;

  for (s = 0; s < 32; s++) {
    u32 seed = s * 131U + 7U;
    u8 mv = ai_choose_move(board, CELL_WHITE, 4, hist1, 1, &seed);
    ASSERT_TRUE(mv < BOARD_SIZE);
    ASSERT_TRUE(reversi_get_flips(board, mv, CELL_WHITE, NULL) > 0);
    if (!seen1[mv]) {
      seen1[mv] = 1;
      distinct1++;
    }
  }
  ASSERT_TRUE(distinct1 >= 2);

  /* 2-move position (after D3, C5) */
  board[34] = CELL_WHITE;
  board[27] = CELL_WHITE;
  board[35] = CELL_WHITE;
  {
    u32 seed = 99U;
    u8 mv = ai_choose_move(board, CELL_BLACK, 5, hist2, 2, &seed);
    ASSERT_TRUE(mv < BOARD_SIZE);
    ASSERT_TRUE(reversi_get_flips(board, mv, CELL_BLACK, NULL) > 0);
  }

  /* 3-move position (after D3, C5, F6) */
  board[45] = CELL_BLACK;
  board[36] = CELL_BLACK;
  {
    u32 seed = 123U;
    u8 mv = ai_choose_move(board, CELL_WHITE, 5, hist3, 3, &seed);
    ASSERT_TRUE(mv < BOARD_SIZE);
    ASSERT_TRUE(reversi_get_flips(board, mv, CELL_WHITE, NULL) > 0);
  }
}

static void test_endgame_solver_10_and_12_empty(void) {
  /* 10-empty endgame (puzzle 11 layout with 8 extra empties on row 0) */
  u8 board[BOARD_SIZE];
  u8 copy[BOARD_SIZE];
  u32 seed = 55;
  u8 mv4, mv5;

  puzzles_unpack(11, board);
  /* Clear A1..H1 (8 squares) + existing 2 empties = 10 empties */
  {
    u8 i;
    for (i = 0; i < 8; i++)
      board[i] = CELL_EMPTY;
  }
  memcpy(copy, board, sizeof(board));

  mv4 = ai_choose_move(board, CELL_BLACK, 4, NULL, 0, &seed);
  ASSERT_TRUE(mv4 < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv4, CELL_BLACK, NULL) > 0);
  ASSERT_TRUE(memcmp(board, copy, sizeof(board)) == 0);

  mv5 = ai_choose_move(board, CELL_BLACK, 5, NULL, 0, &seed);
  ASSERT_TRUE(mv5 < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv5, CELL_BLACK, NULL) > 0);

  /* Clear A2..B2 -> 12 empties for Level 5 iterative deepening */
  board[8] = CELL_EMPTY;
  board[9] = CELL_EMPTY;
  mv5 = ai_choose_move(board, CELL_BLACK, 5, NULL, 0, &seed);
  ASSERT_TRUE(mv5 < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(board, mv5, CELL_BLACK, NULL) > 0);
}

static void test_default_theme_is_vermilion(void) {
  test_sram_reset();
  save_load();
  ASSERT_TRUE(saveData.themeIndex == DEFAULT_THEME_INDEX);

  saveData.themeIndex = 0;
  save_reset_all();
  ASSERT_TRUE(saveData.themeIndex == DEFAULT_THEME_INDEX);
}

static void test_new_puzzles_12_to_15(void) {
  /* Puzzle 12 (EDGE LOCK): H1 (7) wins, A1 (0) fails */
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 12;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(reversi_try_human_move(7));
  step_until_idle();
  while (gGame.screen == SMODE_PLAYING && reversi_is_human_turn()) {
    u32 seed = 1;
    u8 mv2 = ai_choose_move(gGame.board, CELL_BLACK, 5, NULL, 0, &seed);
    ASSERT_TRUE(mv2 < BOARD_SIZE);
    ASSERT_TRUE(reversi_try_human_move(mv2));
    step_until_idle();
  }
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER);
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);

  /* Puzzle 13 (NORTH FORK): H1 (7) solves */
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 13;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(reversi_try_human_move(7));
  step_until_idle();
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);

  /* Puzzle 14 (STAR BURST): D4 (27) flips 7 discs and solves */
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 14;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(reversi_try_human_move(27));
  step_until_idle();
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);

  /* Puzzle 15 (APEX CROWN): F8 (61) wins */
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  gGame.puzzleIndex = 15;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(reversi_try_human_move(61));
  step_until_idle();
  while (gGame.screen == SMODE_PLAYING && reversi_is_human_turn()) {
    u32 seed = 1;
    u8 mvNext = ai_choose_move(gGame.board, CELL_BLACK, 5, NULL, 0, &seed);
    ASSERT_TRUE(mvNext < BOARD_SIZE);
    ASSERT_TRUE(reversi_try_human_move(mvNext));
    step_until_idle();
  }
  ASSERT_TRUE(gGame.puzzleSolved == TRUE);
}

static void test_replay_move_analysis(void) {
  u8 mv;
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_1P;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  gGame.startOpt = START_STD;
  gGame.timeOpt = TIME_NONE;
  reversi_start_match();
  reversi_begin_from_vs();

  mv = first_legal_move();
  ASSERT_TRUE(mv < BOARD_SIZE);
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();

  reversi_start_replay();
  ASSERT_TRUE(gGame.screen == SMODE_REPLAY);
  ASSERT_TRUE(reversi_analyze_replay_move() == TRUE);
  ASSERT_TRUE(gGame.replayAnalysisValid == TRUE);
  ASSERT_TRUE(gGame.replayBestMove < BOARD_SIZE);
  ASSERT_TRUE(reversi_get_flips(gGame.board, gGame.replayBestMove,
                                gGame.historyPlayer[0], NULL) > 0);
  reversi_retry();
  ASSERT_TRUE(gGame.challenge == PRACTICE && gGame.historyLen == 0);
  ASSERT_TRUE(reversi_try_human_move(mv));
}

static void test_move_feedback(void) {
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_2P;
  reversi_start_match();
  saveData.hintsEnabled = 1;
  memset(gGame.board, CELL_EMPTY, sizeof(gGame.board));
  gGame.board[2] = gGame.board[9] = CELL_WHITE;
  gGame.board[17] = CELL_BLACK;
  gGame.cursorRow = 0;
  gGame.cursorCol = 1;
  gGame.legalMask[1] = 1;
  reversi_update_preview();
  ASSERT_TRUE(gGame.danger);
  saveData.hintsEnabled = 0;
  reversi_update_preview();
  ASSERT_TRUE(!gGame.danger);

  memset(gGame.board, CELL_EMPTY, sizeof(gGame.board));
  gGame.board[1] = gGame.board[2] = gGame.board[8] = CELL_WHITE;
  gGame.board[3] = gGame.board[16] = CELL_BLACK;
  gGame.legalMask[0] = 1;
  ASSERT_TRUE(reversi_try_human_move(0));
  u8 delay[BOARD_SIZE] = {0};
  for (u8 i = 0; i < 3; i++)
    delay[gGame.flips[i].pos] = gGame.flips[i].delay;
  ASSERT_TRUE(delay[1] > 0 && delay[1] == delay[8] && delay[2] > delay[1]);
  ASSERT_TRUE(gGame.slowFinish);
}

static void test_challenge_rules(void) {
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_1P;
  gGame.challenge = BLITZ;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(gGame.timeFrames[CELL_BLACK] == 60UL * reversi_fps());
  ASSERT_TRUE(!reversi_suspend_match());
  gGame.timeFrames[CELL_BLACK] = 1;
  u16 rating = saveData.elo;
  reversi_step();
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER && saveData.elo == rating);

  gGame.challenge = SURVIVAL;
  gGame.runFrames = 10;
  gGame.stage = 2;
  reversi_start_match();
  reversi_begin_from_vs();
  reversi_step();
  ASSERT_TRUE(gGame.aiLevel == 3 && gGame.runFrames == 9);
  gGame.stage++;
  reversi_start_match();
  ASSERT_TRUE(gGame.aiLevel == 4 && gGame.runFrames == 9);

  gGame.challenge = CAMPAIGN;
  reversi_start_match();
  ASSERT_TRUE(gGame.board[0] == CELL_WHITE && gGame.board[63] == CELL_WHITE);
  reversi_begin_from_vs();
  gGame.board[0] = CELL_EMPTY;
  for (u8 i = 1; i < 64; i++)
    gGame.board[i] = CELL_BLACK;
  gGame.board[1] = CELL_WHITE;
  gGame.legalMask[0] = 1;
  ASSERT_TRUE(reversi_try_human_move(0));
  step_until_idle();
  ASSERT_TRUE(gGame.chapter == 4 && gGame.slowFinish);
  save_load();
  ASSERT_TRUE((saveData.unlockedRivalsMask & 16) && saveData.elo == rating);

  gGame.challenge = RUSH;
  gGame.stage = 0;
  gGame.gameMode = GMODE_PUZZLE;
  gGame.runFrames = 300;
  reversi_start_match();
  reversi_request_coach();
  ASSERT_TRUE(gGame.coachReason && strlen(gGame.coachReason) <= 11);
  ASSERT_TRUE(reversi_try_human_move(0));
  step_until_idle();
  ASSERT_TRUE(gGame.puzzleIndex == 1 && gGame.stage == 1 &&
              gGame.runFrames < 300);
  gGame.runFrames = 1;
  reversi_step();
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER &&
              gGame.status == STATUS_TIME_OVER);

  gGame.challenge = CUSTOM;
  gGame.gameMode = GMODE_ARCADE;
  gGame.charges = 3;
  gGame.blocks = 2;
  gGame.arcadeSkill = SKILL_SMASH;
  reversi_start_match();
  reversi_begin_from_vs();
  u8 used = 0;
  for (u8 i = 0; i < 64; i++)
    if (gGame.board[i] == CELL_BLOCKED) {
      gGame.cursorRow = i >> 3;
      gGame.cursorCol = i & 7;
      ASSERT_TRUE(reversi_use_skill());
      used++;
    }
  ASSERT_TRUE(used == 2 && gGame.chargesLeft == 1);
  gGame.challenge = BOSS;
  reversi_start_match();
  reversi_begin_from_vs();
  ASSERT_TRUE(gGame.aiLevel == 5);
  gGame.historyLen = 8;
  ASSERT_TRUE(reversi_try_human_move(first_legal_move()));
  step_until_idle();
  ASSERT_TRUE(gGame.bossUsed && gGame.shieldOwner == CELL_WHITE);
}

static void test_multi_slot_suspend_and_replay_bookmarks(void) {
  u8 mv;
  u16 blk1p, blkTrn, blk2p;
  u8 rplSlot = 255;

  test_sram_reset();
  save_load();

  /* Slot 0: 1P match */
  reversi_init();
  gGame.gameMode = GMODE_1P;
  gGame.aiLevel = 1;
  gGame.humanColor = CELL_BLACK;
  reversi_start_match();
  reversi_begin_from_vs();
  mv = first_legal_move();
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();
  blk1p = gGame.countBlack;
  ASSERT_TRUE(reversi_suspend_match());

  /* Slot 1: Tournament match */
  reversi_init();
  gGame.gameMode = GMODE_TOURNEY;
  gGame.tourneyStage = 1;
  reversi_start_match();
  reversi_begin_from_vs();
  mv = first_legal_move();
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();
  blkTrn = gGame.countBlack;
  ASSERT_TRUE(reversi_suspend_match());

  /* Slot 2: 2P match */
  reversi_init();
  gGame.gameMode = GMODE_2P;
  reversi_start_match();
  mv = first_legal_move();
  ASSERT_TRUE(reversi_try_human_move(mv));
  step_until_idle();
  blk2p = gGame.countBlack;
  ASSERT_TRUE(reversi_suspend_match());

  /* Save replay bookmark from 2P history */
  ASSERT_TRUE(reversi_save_replay_bookmark(&rplSlot) == TRUE);
  ASSERT_TRUE(rplSlot < NUM_REPLAY_SLOTS);

  saveData.elo = 1420;
  saveData.puzzlesClearedMask = 7;
  saveData.unlockedRivalsMask = 15;
  saveData.fastFlips = TRUE;
  saveData.soundEnabled = 0;
  save_store();
  save_load();
  ASSERT_TRUE(saveData.fastFlips && !saveData.soundEnabled);

  save_default_settings();
  save_store();
  save_load();
  ASSERT_TRUE(!saveData.fastFlips && saveData.soundEnabled);
  ASSERT_TRUE(saveData.elo == 1420 && saveData.puzzlesClearedMask == 7);
  ASSERT_TRUE(saveData.unlockedRivalsMask == 15);
  ASSERT_TRUE(save_has_suspend_slot(0) == TRUE);
  ASSERT_TRUE(save_has_suspend_slot(1) == TRUE);
  ASSERT_TRUE(save_has_suspend_slot(2) == TRUE);
  ASSERT_TRUE(save_has_replay_slot(rplSlot) == TRUE);

  ASSERT_TRUE(reversi_resume_match_slot(0) == TRUE);
  ASSERT_TRUE(gGame.countBlack == blk1p);
  ASSERT_TRUE(reversi_resume_match_slot(1) == TRUE);
  ASSERT_TRUE(gGame.countBlack == blkTrn);
  ASSERT_TRUE(reversi_resume_match_slot(2) == TRUE);
  ASSERT_TRUE(gGame.countBlack == blk2p);

  ASSERT_TRUE(reversi_load_replay_bookmark(rplSlot) == TRUE);
  ASSERT_TRUE(gGame.screen == SMODE_REPLAY);
  ASSERT_TRUE(gGame.historyLen == 1);
}

static void test_suspend_ownership(void) {
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_1P;
  gGame.timeOpt = TIME_5MIN;
  reversi_start_match();
  reversi_begin_from_vs();
  gGame.timeFrames[CELL_BLACK] = 1;
  ASSERT_TRUE(reversi_suspend_match());
  gGame.gameMode = GMODE_PUZZLE;
  reversi_start_match();
  ASSERT_TRUE(reversi_try_human_move(0));
  step_until_idle();
  save_load();
  ASSERT_TRUE(gGame.puzzleSolved && reversi_resume_match_slot(0));
  reversi_step();
  save_load();
  ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER && !save_has_suspend_slot(0));
}

static void test_puzzle_coach_and_deadline(void) {
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.gameMode = GMODE_PUZZLE;
  for (u8 i = 0; i < NUM_PUZZLES; i++) {
    gGame.puzzleIndex = i;
    reversi_start_match();
    for (u8 n = 0; n < gPuzzles[i].maxMoves && gGame.screen == SMODE_PLAYING;
         n++) {
      reversi_request_coach();
      ASSERT_TRUE(reversi_try_human_move(gGame.coachPos));
      step_until_idle();
    }
    ASSERT_TRUE(gGame.puzzleSolved);
  }
  gGame.challenge = RUSH;
  for (u8 fast = 0; fast < 2; fast++) {
    saveData.fastFlips = fast;
    gGame.stage = 0;
    gGame.runFrames = 14;
    gGame.puzzleIndex = 0;
    reversi_start_match();
    ASSERT_TRUE(reversi_try_human_move(0));
    for (u8 t = 0; t < 14; t++)
      reversi_step();
    ASSERT_TRUE(gGame.screen == SMODE_GAMEOVER && gGame.stage == 1);
  }
}

static void test_arcade_history(void) {
  test_sram_reset();
  save_load();
  for (u8 skill = 0; skill < 3; skill++) {
    reversi_init();
    gGame.gameMode = GMODE_ARCADE;
    gGame.aiLevel = 1;
    gGame.arcadeSkill = (ArcadeSkill)skill;
    gGame.rngSeed = 0;
    reversi_start_match();
    reversi_begin_from_vs();
    reversi_request_coach();
    u8 target = skill == SKILL_SHIELD ? 28 : skill == SKILL_SWAP ? 27 : 10;
    gGame.cursorRow = target / 8;
    gGame.cursorCol = target % 8;
    ASSERT_TRUE(reversi_use_skill());
    ASSERT_TRUE(gGame.coachPos == 255);
    reversi_request_coach();
    ASSERT_TRUE(gGame.coachPos < 64 && gGame.legalMask[gGame.coachPos]);
    ASSERT_TRUE(reversi_suspend_match());
    save_load();
    ASSERT_TRUE(reversi_resume_match());
    while (gGame.screen == SMODE_PLAYING) {
      ASSERT_TRUE(reversi_try_human_move(first_legal_move()));
      step_until_idle();
    }
    u8 board[64], slot;
    memcpy(board, gGame.board, sizeof(board));
    u16 black = gGame.countBlack, white = gGame.countWhite;
    ASSERT_TRUE(reversi_save_replay_bookmark(&slot));
    save_load();
    reversi_init();
    gGame.gameMode = GMODE_2P;
    reversi_start_match();
    ASSERT_TRUE(reversi_try_human_move(19));
    reversi_step();
    ASSERT_TRUE(gGame.animatingFlips && gGame.placeAnim.active);
    ASSERT_TRUE(reversi_load_replay_bookmark(slot));
    ASSERT_TRUE(!gGame.animatingFlips && !gGame.placeAnim.active);
    ASSERT_TRUE(gGame.bonusMask[18] && gGame.bonusMask[45]);
    reversi_replay_step(gGame.historyLen);
    ASSERT_TRUE(memcmp(board, gGame.board, sizeof(board)) == 0);
    ASSERT_TRUE(gGame.countBlack == black && gGame.countWhite == white);
  }
}

static void test_arcade_bookmark_formats(void) {
  test_sram_reset();
  save_load();
  reversi_init();
  gGame.challenge = CUSTOM;
  gGame.gameMode = GMODE_ARCADE;
  gGame.arcadeSkill = SKILL_SMASH;
  gGame.charges = 3;
  gGame.rngSeed = 1;
  reversi_start_match();
  reversi_begin_from_vs();
  const u8 obstacles[] = {19, 20, 43};
  for (u8 i = 0; i < 3; i++) {
    gGame.cursorRow = obstacles[i] / 8;
    gGame.cursorCol = obstacles[i] % 8;
    ASSERT_TRUE(reversi_use_skill());
  }
  ASSERT_TRUE(reversi_try_human_move(19));
  step_until_idle();
  u8 slot;
  ASSERT_TRUE(reversi_save_replay_bookmark(&slot));
  save_load();
  ASSERT_TRUE(reversi_load_replay_bookmark(slot));
  for (u8 i = 0; i < 3; i++)
    ASSERT_TRUE(gGame.board[obstacles[i]] == CELL_EMPTY);
  reversi_replay_step(1);
  ASSERT_TRUE(gGame.board[19] == CELL_BLACK);
  reversi_replay_step(-1);
  ASSERT_TRUE(gGame.board[19] == CELL_EMPTY);

  // A legacy bookmark has neither a skill log nor a bonus mask.
  static ReplayBookmark old;
  old.gameMode = GMODE_ARCADE;
  old.aiLevel = 1;
  old.humanColor = CELL_BLACK;
  old.historyLen = 1;
  old.historyPlayer[0] = CELL_BLACK;
  old.historyPos[0] = 26;
  memcpy(old.startBoard, gGame.startBoard, 64);
  save_replay_store_slot(slot, &old);
  save_load();
  ASSERT_TRUE(reversi_load_replay_bookmark(slot));
  ASSERT_TRUE(gGame.bonusMask[25] && gGame.bonusMask[38]);
  ASSERT_TRUE(gGame.board[19] == CELL_BLOCKED);
}

static void test_version_metadata(void) {
  char buf[16];
  sprintf(buf, "%u.%u.%u", (unsigned)GAME_VERSION_MAJOR,
          (unsigned)GAME_VERSION_MINOR, (unsigned)GAME_VERSION_PATCH);
  ASSERT_TRUE(strcmp(buf, GAME_VERSION_STR) == 0);
  ASSERT_TRUE(strcmp(GAME_VERSION_TAG, "V" GAME_VERSION_STR) == 0);
  ASSERT_TRUE(strlen(GAME_VERSION_TAG) <= 10);
  ASSERT_TRUE(strlen(GAME_ROM_REVISION) == 2);
  ASSERT_TRUE(strlen(GAME_ROM_SERIAL) == 14);
  ASSERT_TRUE(strlen(GAME_ROM_NOTES) == 40);
  ASSERT_TRUE(strstr(GAME_ROM_NOTES, GAME_VERSION_TAG) != NULL);
}

int main(void) {
  printf("Running Turbo Reversi host unit tests...\n");
  RUN_TEST(test_xot_openings_all_legal);
  RUN_TEST(test_pgoal_win_puzzles_solvable);
  RUN_TEST(test_all_puzzles_have_legal_moves);
  RUN_TEST(test_arcade_undo_restores_skill_and_shield);
  RUN_TEST(test_replay_clears_active_shield);
  RUN_TEST(test_sram_suspend_loads_without_rev4);
  RUN_TEST(test_win_streak_saturates_at_255);
  RUN_TEST(test_ai_book_and_nonstandard_guard);
  RUN_TEST(test_ai_search_with_blocked_squares);
  RUN_TEST(test_ai_handles_more_than_32_legal_moves);
  RUN_TEST(test_text_width_invariants);
  RUN_TEST(test_pal_50hz_timing);
  RUN_TEST(test_opening_book_diversity_and_legality);
  RUN_TEST(test_endgame_solver_10_and_12_empty);
  RUN_TEST(test_default_theme_is_vermilion);
  RUN_TEST(test_new_puzzles_12_to_15);
  RUN_TEST(test_replay_move_analysis);
  RUN_TEST(test_move_feedback);
  RUN_TEST(test_challenge_rules);
  RUN_TEST(test_multi_slot_suspend_and_replay_bookmarks);
  RUN_TEST(test_suspend_ownership);
  RUN_TEST(test_puzzle_coach_and_deadline);
  RUN_TEST(test_arcade_history);
  RUN_TEST(test_arcade_bookmark_formats);
  RUN_TEST(test_version_metadata);
  printf("Results: %d run, %d failed\n", testsRun, testsFailed);
  return testsFailed ? 1 : 0;
}
