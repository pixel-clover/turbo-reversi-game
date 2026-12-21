#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "audio.h"
#include "puzzles.h"
#include "reversi.h"
#include "save.h"
#include "sram.h"

/* --- SGDK / audio mocks for host testing --- */

static u8 mockSram[8192];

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
    ASSERT_TRUE(strlen(ai_vs_quote(lvl)) <= 24);
    for (mood = 0; mood < 4; mood++) {
      ASSERT_TRUE(strlen(ai_mood_quip(lvl, mood)) <= 10);
    }
  }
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
  RUN_TEST(test_ai_handles_more_than_32_legal_moves);
  RUN_TEST(test_text_width_invariants);
  printf("Results: %d run, %d failed\n", testsRun, testsFailed);
  return testsFailed ? 1 : 0;
}
