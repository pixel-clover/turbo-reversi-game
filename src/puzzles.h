#ifndef PUZZLES_H
#define PUZZLES_H

#include "genesis.h"

#define NUM_PUZZLES 12

typedef enum {
  PGOAL_CORNER = 0,
  PGOAL_SWING5,
  PGOAL_SWING6,
  PGOAL_WIN
} PuzzleGoal;

typedef struct {
  const char *name;
  const char *goalDesc;
  u8 maxMoves;
  u8 goalType;
  u8 packedBoard[16];
} PuzzleDef;

extern const PuzzleDef gPuzzles[NUM_PUZZLES];

void puzzles_unpack(u8 index, u8 *outBoard);

#endif /* PUZZLES_H */
