#include "ai.h"
#ifndef SGDK_GCC
#include <string.h>
#endif
#include "reversi.h"

static const char *const AI_FULL_NAMES[5] = {
    "LV1 NYX", "LV2 LILITH", "LV3 MORGANA", "LV4 REINA", "LV5 DON AVI"};

static const char *const AI_SHORT_NAMES[5] = {"NYX", "LILITH", "MORGANA",
                                              "REINA", "DON AVI"};

static const char *const AI_HUD_NAMES[5] = {
    "LV1 NYX", "LV2 LILITH", "L3 MORGANA", "LV4 REINA", "LV5 DON AVI"};

const char *ai_level_name(u8 level) {
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return AI_FULL_NAMES[level - 1];
}

const char *ai_short_name(u8 level) {
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return AI_SHORT_NAMES[level - 1];
}

const char *ai_hud_name(u8 level) {
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return AI_HUD_NAMES[level - 1];
}

const char *ai_title_name(u8 level) {
  static const char *const TITLES[5] = {
      "ACE", "BOARD TRICKSTER", "THE TACTICIAN", "THE QUEEN", "TOP BOSS"};
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return TITLES[level - 1];
}

u16 ai_elo(u8 level) {
  static const u16 ELOS[5] = {1000, 1200, 1400, 1600, 1850};
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return ELOS[level - 1];
}

const char *ai_vs_quote(u8 level) {
  static const char *const QUOTES[5] = {
      "LET'S SEE YOUR BEST.", "WATCH YOUR CORNERS.", "SIX MOVES AHEAD OF YOU.",
      "THE CORNERS ARE MINE.", "THE HOUSE NEVER LOSES."};
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return QUOTES[level - 1];
}

const char *ai_mood_quip(u8 level, u8 mood) {
  static const char *const QUIPS[5][4] = {
      {"YOUR TURN.", "THINKING..", "NICE SHOT!", "GOT YOU!"},
      {"GO AHEAD!", "LET'S SEE.", "OH, CLEVER", "TRAPPED!"},
      {"CURIOUS.", "STUDYING.", "UNEXPECTED", "FORESEEN."},
      {"YOUR MOVE.", "PONDERING.", "BOLD MOVE.", "TOO EASY."},
      {"PLAY ON.", "CHECKING..", "IMPRESSIVE", "GAME OVER."}};
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  if (mood > 3)
    mood = 0;
  return QUIPS[level - 1][mood];
}

static const s16 POS_WEIGHTS[BOARD_SIZE] = {
    100, -25, 12, 6,  6,  12, -25, 100, -25, -45, -4, -2, -2, -4, -45, -25,
    12,  -4,  4,  2,  2,  4,  -4,  12,  6,   -2,  2,  1,  1,  2,  -2,  6,
    6,   -2,  2,  1,  1,  2,  -2,  6,   12,  -4,  4,  2,  2,  4,  -4,  12,
    -25, -45, -4, -2, -2, -4, -45, -25, 100, -25, 12, 6,  6,  12, -25, 100};

static u8 opp_of(u8 p) { return (p == CELL_BLACK) ? CELL_WHITE : CELL_BLACK; }

/* Symmetry normalization: maps first move to D3 (r=2, c=3 -> 19) */
#define P(colCh, rowNum) ((u8)(((rowNum) - 1) * 8 + ((colCh) - 'A')))

static u8 norm_pos(u8 pos, u8 sym) {
  u8 r = (u8)(pos >> 3);
  u8 c = (u8)(pos & 7);
  switch (sym) {
  case 1:
    return (u8)((c << 3) | r); /* C4 -> D3 */
  case 2:
    return (u8)(((7 - c) << 3) | (7 - r)); /* F5 -> D3 */
  case 3:
    return (u8)(((7 - r) << 3) | (7 - c)); /* E6 -> D3 */
  default:
    return pos; /* D3 */
  }
}

static u8 denorm_pos(u8 pos, u8 sym) {
  /* All 4 symmetries above are involutions! */
  return norm_pos(pos, sym);
}

typedef struct {
  u8 len;
  u8 seq[6];
} BookLine;

/* Classic tournament openings normalized to D3 */
static const BookLine OPENING_BOOK[] = {
    /* Diagonal openings (D3 C3 ...) */
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('B', 4), P('D', 2)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('F', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('B', 5), P('D', 2)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('D', 6), P('F', 4)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('E', 3), P('F', 5), P('C', 5)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('E', 3), P('C', 2), P('B', 3)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('E', 3), P('F', 4), P('C', 5)}},
    {6, {P('D', 3), P('C', 3), P('E', 6), P('F', 4), P('F', 5), P('E', 3)}},
    /* Perpendicular openings (D3 C5 ...) */
    {6, {P('D', 3), P('C', 5), P('F', 6), P('F', 5), P('E', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('E', 3), P('C', 3), P('F', 5)}},
    {6, {P('D', 3), P('C', 5), P('D', 6), P('E', 3), P('F', 4), P('C', 3)}},
    {6, {P('D', 3), P('C', 5), P('D', 6), P('E', 3), P('B', 4), P('C', 3)}},
    {6, {P('D', 3), P('C', 5), P('E', 6), P('F', 5), P('C', 4), P('C', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('F', 5), P('F', 4), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('F', 5), P('D', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('E', 6), P('F', 5), P('C', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('D', 6), P('E', 3), P('F', 5), P('C', 3)}},
    {6, {P('D', 3), P('C', 5), P('C', 6), P('E', 3), P('F', 3), P('F', 4)}},
    {6, {P('D', 3), P('C', 5), P('B', 6), P('E', 3), P('F', 3), P('C', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('E', 3), P('C', 6), P('F', 5)}},
    /* Parallel openings (D3 E3 ...) */
    {6, {P('D', 3), P('E', 3), P('F', 4), P('C', 5), P('E', 6), P('F', 5)}},
    {6, {P('D', 3), P('E', 3), P('F', 5), P('C', 5), P('C', 4), P('C', 3)}},
    {6, {P('D', 3), P('E', 3), P('F', 4), P('C', 3), P('F', 5), P('E', 6)}},
    {6, {P('D', 3), P('E', 3), P('F', 4), P('C', 5), P('D', 6), P('E', 6)}}};

static u8 ai_book_lookup(const u8 *b, u8 player, const u8 *histPos, u8 histLen,
                         u32 *rngSeed) {
  u8 sym = 0;
  u8 i, k;
  u8 first;
  u8 discs = 0;
  u8 candidates[16];
  u8 candCount = 0;

  if (histLen == 0 || histLen > 5 || histPos == NULL)
    return 255;
  for (i = 0; i < BOARD_SIZE; i++) {
    if (b[i] == CELL_BLOCKED)
      return 255;
    if (b[i] == CELL_BLACK || b[i] == CELL_WHITE)
      discs++;
  }
  if (discs != (u8)(4 + histLen))
    return 255;
  first = histPos[0];
  if (first == P('D', 3))
    sym = 0;
  else if (first == P('C', 4))
    sym = 1;
  else if (first == P('F', 5))
    sym = 2;
  else if (first == P('E', 6))
    sym = 3;
  else
    return 255;

  for (i = 0; i < (u8)(sizeof(OPENING_BOOK) / sizeof(OPENING_BOOK[0])); i++) {
    const BookLine *line = &OPENING_BOOK[i];
    bool match = TRUE;
    if (line->len <= histLen)
      continue;
    for (k = 0; k < histLen; k++) {
      if (norm_pos(histPos[k], sym) != line->seq[k]) {
        match = FALSE;
        break;
      }
    }
    if (match) {
      u8 reply = denorm_pos(line->seq[histLen], sym);
      if (reversi_get_flips(b, reply, player, NULL) > 0) {
        bool dup = FALSE;
        for (k = 0; k < candCount; k++) {
          if (candidates[k] == reply) {
            dup = TRUE;
            break;
          }
        }
        if (!dup && candCount < 16) {
          candidates[candCount++] = reply;
        }
      }
    }
  }
  if (candCount == 0)
    return 255;
  if (candCount == 1 || rngSeed == NULL)
    return candidates[0];
  *rngSeed = (*rngSeed) * 1664525UL + 1013904223UL;
  return candidates[((*rngSeed) >> 8) % candCount];
}

#define AI_TT_SIZE 512
#define AI_TT_MASK (AI_TT_SIZE - 1)
#define TT_EXACT 1
#define TT_LOWER 2
#define TT_UPPER 3
#define AI_INF 30000
#define ZOB_SIDE 0x9E3779B9UL

typedef struct {
  u32 key;
  s16 score;
  u8 depth;
  u8 flag;
  u8 bestMove;
  u8 gen;
} AiTtEntry;

static AiTtEntry aiTt[AI_TT_SIZE];
static u32 zobTable[BOARD_SIZE][3];
static bool zobReady = FALSE;
static u8 aiTtGen = 0;
static u16 aiNodesLeft = 0;
static bool aiAborted = FALSE;

static void zob_init(void) {
  u32 s = 0x243F6A88UL;
  u8 i, c;
  if (zobReady)
    return;
  for (i = 0; i < BOARD_SIZE; i++) {
    zobTable[i][0] = 0;
    for (c = 1; c <= 2; c++) {
      s ^= s << 13;
      s ^= s >> 17;
      s ^= s << 5;
      zobTable[i][c] = s;
    }
  }
  zobReady = TRUE;
}

static u32 zob_hash_board(const u8 *b, u8 player) {
  u32 h = (player == CELL_WHITE) ? ZOB_SIDE : 0UL;
  u8 i;
  for (i = 0; i < BOARD_SIZE; i++) {
    u8 v = b[i];
    if (v == CELL_BLACK || v == CELL_WHITE) {
      h ^= zobTable[i][v];
    }
  }
  return h;
}

// The empty rim stops a ray without a bounds check at every disc.
typedef struct {
  u8 cells[100];
  u8 empty[BOARD_SIZE];
  u8 count;
  s16 weight, diff;
} SearchBoard;
static SearchBoard work;

static u8 padded(u8 pos) { return 11 + pos + 2 * (pos >> 3); }

static u32 start_search(SearchBoard *work, const u8 *b, u8 player) {
  zob_init();
  aiTtGen++;
  if (aiTtGen == 0) {
    for (u16 t = 0; t < AI_TT_SIZE; t++)
      aiTt[t].gen = 0;
    aiTtGen = 1;
  }
  aiAborted = FALSE;
  memset(work, 0, sizeof(*work));
  for (u8 i = 0; i < BOARD_SIZE; i++) {
    work->cells[padded(i)] = b[i];
    if (b[i] == CELL_EMPTY)
      work->empty[work->count++] = i;
    else if (b[i] == CELL_BLACK || b[i] == CELL_WHITE) {
      s16 sign = b[i] == CELL_BLACK ? 1 : -1;
      work->weight += sign * POS_WEIGHTS[i];
      work->diff += sign;
    }
  }
  return zob_hash_board(b, player);
}

static inline bool captures(const u8 *cell, s16 step, u8 player, u8 opp) {
  if (cell[step] != opp)
    return FALSE;
  cell += step * 2;
  while (*cell == opp)
    cell += step;
  return *cell == player;
}

static u8 search_moves(const SearchBoard *b, u8 player, u8 *moves) {
  u8 count = 0, opp = opp_of(player);
  for (u8 i = 0; i < b->count; i++) {
    u8 pos = b->empty[i];
    const u8 *cell = b->cells + padded(pos);
    if (*cell != CELL_EMPTY)
      continue;
    if (captures(cell, -1, player, opp) || captures(cell, 1, player, opp) ||
        captures(cell, -10, player, opp) || captures(cell, 10, player, opp) ||
        captures(cell, -11, player, opp) || captures(cell, 11, player, opp) ||
        captures(cell, -9, player, opp) || captures(cell, 9, player, opp)) {
      if (moves)
        moves[count] = pos;
      count++;
    }
  }
  return count;
}

static u32 make_move_hash(SearchBoard *b, u8 pos, u8 player, u8 *flips,
                          u8 *flipCnt, u32 hash) {
  static const s8 steps[8] = {-11, -10, -9, -1, 1, 9, 10, 11};
  static const s8 offsets[8] = {-9, -8, -7, -1, 1, 7, 8, 9};
  u8 opp = opp_of(player), cnt = 0;
  u8 *cell = b->cells + padded(pos);
  s16 weight = POS_WEIGHTS[pos];
  for (u8 d = 0; d < 8; d++) {
    s16 step = steps[d];
    if (!captures(cell, step, player, opp))
      continue;
    u8 fp = pos;
    for (u8 *p = cell + step; *p == opp && cnt < MAX_FLIPS; p += step) {
      fp += offsets[d];
      *p = player;
      flips[cnt++] = fp;
      weight += 2 * POS_WEIGHTS[fp];
      hash ^= zobTable[fp][opp] ^ zobTable[fp][player];
    }
  }
  *cell = player;
  *flipCnt = cnt;
  b->weight += player == CELL_BLACK ? weight : -weight;
  b->diff += player == CELL_BLACK ? 1 + 2 * cnt : -1 - 2 * cnt;
  return hash ^ zobTable[pos][player] ^ ZOB_SIDE;
}

static void unmake_move(SearchBoard *b, u8 pos, u8 player, const u8 *flips,
                        u8 cnt) {
  b->cells[padded(pos)] = CELL_EMPTY;
  s16 weight = POS_WEIGHTS[pos];
  for (u8 i = 0; i < cnt; i++) {
    b->cells[padded(flips[i])] = opp_of(player);
    weight += 2 * POS_WEIGHTS[flips[i]];
  }
  b->weight -= player == CELL_BLACK ? weight : -weight;
  b->diff -= player == CELL_BLACK ? 1 + 2 * cnt : -1 - 2 * cnt;
}

static s16 evaluate_board(const SearchBoard *b, u8 player, bool endgame,
                          bool shogunBonus, bool fastEval) {
  if (endgame)
    return (player == CELL_BLACK ? b->diff : -b->diff) * 100;
  s16 score = player == CELL_BLACK ? b->weight : -b->weight;
  u8 i;
  /* Corner-adjacency stability bonus for Level 5 */
  if (shogunBonus) {
    static const u8 corners[4] = {0, 7, 56, 63};
    static const u8 adj[4][2] = {{1, 8}, {6, 15}, {48, 57}, {55, 62}};
    for (i = 0; i < 4; i++) {
      u8 c = b->cells[padded(corners[i])];
      if (c != CELL_EMPTY) {
        s32 bonus = (c == player) ? 35 : -35;
        if (b->cells[padded(adj[i][0])] == c)
          score += bonus;
        if (b->cells[padded(adj[i][1])] == c)
          score += bonus;
      }
    }
  }

  if (!fastEval) {
    s16 myMob = (s16)search_moves(b, player, NULL);
    s16 opMob = (s16)search_moves(b, opp_of(player), NULL);
    score += (s32)(myMob - opMob) * 6;
  }

  if (score > 20000)
    score = 20000;
  if (score < -20000)
    score = -20000;
  return (s16)score;
}

static void sort_moves(u8 *moves, u8 count, u8 ttMove) {
  u8 i, j;
  u8 start = 0;
  if (ttMove < BOARD_SIZE) {
    for (i = 0; i < count; i++) {
      if (moves[i] == ttMove) {
        moves[i] = moves[0];
        moves[0] = ttMove;
        start = 1;
        break;
      }
    }
  }
  for (i = (u8)(start + 1); i < count; i++) {
    u8 key = moves[i];
    s16 kw = POS_WEIGHTS[key];
    j = i;
    while (j > start && POS_WEIGHTS[moves[j - 1]] < kw) {
      moves[j] = moves[j - 1];
      j--;
    }
    moves[j] = key;
  }
}

static s16 negamax(SearchBoard *b, u8 player, u8 depth, s16 alpha, s16 beta,
                   bool endgame, bool shogun, bool fastEval, u32 hash,
                   bool canAbort) {
  u8 moves[BOARD_SIZE];
  u8 cnt;
  u8 i;
  u8 ttMove = 255;
  s16 alphaOrig = alpha;
  s16 best = -AI_INF;
  u8 bestMove = 255;
  AiTtEntry *entry;

  if (canAbort) {
    if (aiNodesLeft == 0) {
      aiAborted = TRUE;
      return 0;
    }
    aiNodesLeft--;
  }

  entry = &aiTt[hash & AI_TT_MASK];
  if (entry->gen == aiTtGen && entry->key == hash) {
    ttMove = entry->bestMove;
    if (entry->depth >= depth) {
      if (entry->flag == TT_EXACT)
        return entry->score;
      if (entry->flag == TT_LOWER && entry->score > alpha)
        alpha = entry->score;
      else if (entry->flag == TT_UPPER && entry->score < beta)
        beta = entry->score;
      if (alpha >= beta)
        return entry->score;
    }
  }

  if (depth == 0) {
    return evaluate_board(b, player, endgame, shogun, fastEval);
  }

  cnt = search_moves(b, player, moves);
  if (cnt == 0) {
    u8 opp = opp_of(player);
    if (search_moves(b, opp, NULL) == 0) {
      return evaluate_board(b, player, TRUE, FALSE, TRUE);
    }
    return (s16)(-negamax(b, opp, (u8)(depth - 1), (s16)(-beta), (s16)(-alpha),
                          endgame, shogun, fastEval, hash ^ ZOB_SIDE,
                          canAbort));
  }

  if (depth >= 2 || ttMove < BOARD_SIZE) {
    sort_moves(moves, cnt, ttMove);
  }

  for (i = 0; i < cnt; i++) {
    u8 flips[MAX_FLIPS];
    u8 flipCnt = 0;
    u32 nextHash = make_move_hash(b, moves[i], player, flips, &flipCnt, hash);
    s16 val = (s16)(-negamax(b, opp_of(player), (u8)(depth - 1), (s16)(-beta),
                             (s16)(-alpha), endgame, shogun, fastEval, nextHash,
                             canAbort));
    unmake_move(b, moves[i], player, flips, flipCnt);

    if (aiAborted)
      return 0;

    if (val > best) {
      best = val;
      bestMove = moves[i];
    }
    if (best > alpha)
      alpha = best;
    if (alpha >= beta)
      break;
  }

  entry->key = hash;
  entry->score = best;
  entry->depth = depth;
  entry->bestMove = bestMove;
  entry->gen = aiTtGen;
  if (best <= alphaOrig)
    entry->flag = TT_UPPER;
  else if (best >= beta)
    entry->flag = TT_LOWER;
  else
    entry->flag = TT_EXACT;

  return best;
}

static u8 search_root_depth(SearchBoard *work, u8 *moves, u8 cnt, u8 player,
                            u8 depth, bool endgame, bool shogun, bool fastEval,
                            u32 hash, bool canAbort, u8 hintMove) {
  u8 i;
  s16 bestScore = -AI_INF;
  u8 bestMove = moves[0];

  sort_moves(moves, cnt, hintMove);
  bestMove = moves[0];

  for (i = 0; i < cnt; i++) {
    u8 flips[MAX_FLIPS];
    u8 flipCnt = 0;
    u32 nextHash =
        make_move_hash(work, moves[i], player, flips, &flipCnt, hash);
    s16 bonus = 0;
    if (!endgame) {
      if (depth == 1 && !fastEval &&
          ((moves[i] & 7) == 0 || (moves[i] & 7) == 7 || moves[i] < 8 ||
           moves[i] >= 56))
        bonus = 12;
      else if (fastEval && depth >= 2 && !canAbort) {
        u8 replies = search_moves(work, opp_of(player), NULL);
        if (depth == 2)
          bonus = replies ? 0 : 40;
        else
          bonus = -(s16)replies * (shogun ? 2 : 4);
      }
    }
    s16 sc = bonus - negamax(work, opp_of(player), depth - 1, -AI_INF,
                             bonus - bestScore, endgame, shogun, fastEval,
                             nextHash, canAbort);
    unmake_move(work, moves[i], player, flips, flipCnt);

    if (aiAborted)
      return 255;

    if (sc > bestScore) {
      bestScore = sc;
      bestMove = moves[i];
    }
  }
  return bestMove;
}

u8 ai_choose_move(const u8 *b, u8 player, u8 level, const u8 *histPos,
                  u8 histLen, u32 *rngSeed) {
  u8 moves[BOARD_SIZE];
  u8 cnt = reversi_count_legal(b, player, moves);
  u8 empty = 0;
  u8 i;
  u8 bestMove;
  s32 bestScore = -1000000L;
  bool shogun = (level >= 5);
  u32 hash;

  if (cnt == 0)
    return 255;
  if (cnt == 1)
    return moves[0];

  if (level >= 3) {
    u8 book = ai_book_lookup(b, player, histPos, histLen, rngSeed);
    if (book < BOARD_SIZE)
      return book;
  }

  if (level <= 1) {
    *rngSeed = (*rngSeed) * 1664525UL + 1013904223UL;
    bestMove = moves[(*rngSeed) % cnt];
    for (i = 0; i < cnt; i++) {
      u8 flips = reversi_get_flips(b, moves[i], player, NULL);
      *rngSeed = (*rngSeed) * 1664525UL + 1013904223UL;
      s32 sc =
          (s32)flips * 4 + (POS_WEIGHTS[moves[i]] >> 2) + (s32)((*rngSeed) & 7);
      if (sc > bestScore) {
        bestScore = sc;
        bestMove = moves[i];
      }
    }
    return bestMove;
  }

  hash = start_search(&work, b, player);
  empty = work.count;
  if (level == 2) {
    return search_root_depth(&work, moves, cnt, player, 1, FALSE, FALSE, FALSE,
                             hash, FALSE, 255);
  }
  if (level == 3) {
    return search_root_depth(&work, moves, cnt, player, 2, FALSE, FALSE, TRUE,
                             hash, FALSE, 255);
  }

  if ((level == 4 && empty <= 10) || (level >= 5 && empty <= 12)) {
    u8 d;
    u8 maxD = empty;
    bestMove = search_root_depth(&work, moves, cnt, player, 3, FALSE, shogun,
                                 TRUE, hash, FALSE, 255);
    aiNodesLeft = (level >= 5) ? 3600 : 2400;
    for (d = 4; d <= maxD; d++) {
      u8 cand = search_root_depth(&work, moves, cnt, player, d, TRUE, FALSE,
                                  TRUE, hash, TRUE, bestMove);
      if (aiAborted || cand >= BOARD_SIZE)
        break;
      bestMove = cand;
    }
    return bestMove;
  }

  return search_root_depth(&work, moves, cnt, player, 3, FALSE, shogun, TRUE,
                           hash, FALSE, 255);
}

u8 ai_analyze_position(const u8 *b, u8 player, u8 playedPos,
                       s16 *outPlayedScore, s16 *outBestScore) {
  u8 moves[BOARD_SIZE];
  u8 cnt = reversi_count_legal(b, player, moves);
  u8 i;
  u8 bestMove = 255;
  s16 bestScore = -AI_INF;
  s16 playedScore = 0;
  bool foundPlayed = FALSE;
  u32 hash;

  if (cnt == 0) {
    if (outPlayedScore)
      *outPlayedScore = 0;
    if (outBestScore)
      *outBestScore = 0;
    return 255;
  }

  hash = start_search(&work, b, player);
  sort_moves(moves, cnt, 255);

  for (i = 0; i < cnt; i++) {
    u8 flips[MAX_FLIPS];
    u8 flipCnt = 0;
    u32 nextHash =
        make_move_hash(&work, moves[i], player, flips, &flipCnt, hash);
    s16 sc = (s16)(-negamax(&work, opp_of(player), 1, -AI_INF, AI_INF, FALSE,
                            FALSE, TRUE, nextHash, FALSE));
    unmake_move(&work, moves[i], player, flips, flipCnt);
    if (sc > bestScore) {
      bestScore = sc;
      bestMove = moves[i];
    }
    if (moves[i] == playedPos) {
      playedScore = sc;
      foundPlayed = TRUE;
    }
  }

  if (outBestScore)
    *outBestScore = bestScore;
  if (outPlayedScore)
    *outPlayedScore = foundPlayed ? playedScore : bestScore;
  return bestMove;
}
