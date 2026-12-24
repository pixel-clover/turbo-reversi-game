#include "ai.h"
#include "reversi.h"

// Genesis Plus GX exposes these 16-bit words through Libretro system RAM.
#define SAMPLES 36
volatile u16 aiBench[2 + SAMPLES * 6];
static u8 board[BOARD_SIZE], moves[BOARD_SIZE], flips[MAX_FLIPS];

static void measure(u8 game, u8 empty, u8 count, u8 player, u8 level) {
  u32 rng = 55;
  u8 copy[BOARD_SIZE];
  memcpy(copy, board, BOARD_SIZE);
  SYS_doVBlankProcess();
  u32 start = vtimer;
  u8 move = ai_choose_move(board, player, level, NULL, 0, &rng);
  u32 frames = vtimer - start;
  u16 offset = 2 + aiBench[1] * 6;
  aiBench[offset] = game;
  aiBench[offset + 1] = empty;
  aiBench[offset + 2] = count;
  aiBench[offset + 3] = level;
  aiBench[offset + 4] = move;
  aiBench[offset + 5] = frames;
  for (u8 i = 0; i < BOARD_SIZE; i++)
    if (copy[i] != board[i])
      aiBench[0] = 0xBAD;
  if (!reversi_get_flips(copy, move, player, NULL))
    aiBench[0] = 0xBAD;
  aiBench[1]++;
}

int main(bool hardReset) {
  u32 seed = 1234;
  gGame.shieldPos = 255;
  aiBench[0] = 0xA1B0;
  for (u8 game = 1; game <= 4; game++) {
    memset(board, 0, BOARD_SIZE);
    board[27] = board[36] = CELL_WHITE;
    board[28] = board[35] = CELL_BLACK;
    u8 player = CELL_BLACK;
    for (u8 empty = 60; empty >= 10; empty--) {
      u8 count = reversi_count_legal(board, player, moves);
      if (!count) {
        player = 3 - player;
        count = reversi_count_legal(board, player, moves);
        if (!count)
          break;
      }
      if (empty == 32 || empty == 10 || empty == 12) {
        for (u8 level = empty == 32 ? 1 : 4; level <= 5; level++)
          measure(game, empty, count, player, level);
      }
      // Keep fixtures independent of AI choices.
      seed = seed * 1664525UL + 1013904223UL;
      u8 pos = moves[(seed >> 16) % count];
      u8 n = reversi_get_flips(board, pos, player, flips);
      board[pos] = player;
      for (u8 i = 0; i < n; i++)
        board[flips[i]] = player;
      player = 3 - player;
    }
  }
  for (;;)
    SYS_doVBlankProcess();
}
