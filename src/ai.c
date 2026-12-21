#include "ai.h"
#include "reversi.h"

static const char *const AI_FULL_NAMES[5] = {
    "LV1 NYX", "LV2 LILITH", "LV3 MORGANA", "LV4 REINA", "LV5 DON HAM"};

static const char *const AI_SHORT_NAMES[5] = {"NYX", "LILITH", "MORGANA",
                                              "REINA", "DON HAM"};

static const char *const AI_HUD_NAMES[5] = {
    "LV1 NYX", "LV2 LILITH", "L3 MORGANA", "LV4 REINA", "LV5 DON HAM"};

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
      "PUNK GOTH", "PASTEL GOTH", "DARK SCHOLAR", "VELVET QUEEN", "SHADE BOSS"};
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
      "READY TO GET REKT?", "CUTE MOVES WON'T SAVE U",
      "I READ YOUR NEXT 6 MOVES", "CORNERS BELONG TO ME.",
      "DEAL WITH IT. *SQUEAK*"};
  if (level < 1)
    level = 1;
  if (level > 5)
    level = 5;
  return QUOTES[level - 1];
}

const char *ai_mood_quip(u8 level, u8 mood) {
  static const char *const QUIPS[5][4] = {
      {"BRING IT!", "HMM...", "NO WAY!!", "TOO SLOW!"},
      {"SO SPOOKY", "LET'S SEE", "EEK!! NO!", "HEE-HEE!"},
      {"CURIOUS.", "STUDYING.", "ILLOGICAL", "FORESEEN."},
      {"YOUR MOVE", "PONDERING", "HOW DARE!", "TOO EASY."},
      {"*SQUEAK*", "NIBBLING..", "MY SEEDS!!", "TOO COOL."}};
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
    /* Diagonal / Tiger / Rose / Buffalo / Heath */
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('B', 4), P('D', 2)}},
    {6, {P('D', 3), P('C', 3), P('C', 4), P('C', 5), P('F', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('F', 5), P('E', 6), P('E', 3)}},
    {6, {P('D', 3), P('C', 5), P('F', 6), P('E', 3), P('C', 3), P('F', 5)}},
    {6, {P('D', 3), P('C', 5), P('D', 6), P('E', 3), P('F', 4), P('C', 3)}},
    {6, {P('D', 3), P('E', 3), P('F', 4), P('C', 5), P('E', 6), P('F', 5)}},
    {5, {P('D', 3), P('C', 5), P('E', 6), P('F', 5), P('C', 4), 0}},
    {5, {P('D', 3), P('C', 3), P('C', 4), P('E', 3), P('F', 5), 0}},
    {5, {P('D', 3), P('C', 5), P('D', 6), P('E', 3), P('B', 4), 0}},
    {4, {P('D', 3), P('C', 3), P('E', 6), P('F', 4), 0, 0}}};

static u8 ai_book_lookup(const u8 *b, u8 player, const u8 *histPos,
                         u8 histLen) {
  u8 sym = 0;
  u8 i, k;
  u8 first;
  u8 discs = 0;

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
        return reply;
      }
    }
  }
  return 255;
}

static void apply_fast(u8 *b, u8 pos, u8 player) {
  u8 flips[MAX_FLIPS];
  u8 cnt = reversi_get_flips(b, pos, player, flips);
  u8 i;
  b[pos] = player;
  for (i = 0; i < cnt; i++)
    b[flips[i]] = player;
}

static s32 evaluate_board(const u8 *b, u8 rootPlayer, bool endgame,
                          bool shogunBonus, bool fastEval) {
  u8 opp = opp_of(rootPlayer);
  s32 score = 0;
  u8 i;

  if (endgame) {
    s16 diff = 0;
    for (i = 0; i < BOARD_SIZE; i++) {
      if (b[i] == rootPlayer)
        diff++;
      else if (b[i] == opp)
        diff--;
    }
    return (s32)diff * 100;
  }

  for (i = 0; i < BOARD_SIZE; i++) {
    if (b[i] == rootPlayer)
      score += POS_WEIGHTS[i];
    else if (b[i] == opp)
      score -= POS_WEIGHTS[i];
  }

  /* Corner-adjacency stability bonus for Shogun */
  if (shogunBonus) {
    static const u8 corners[4] = {0, 7, 56, 63};
    static const u8 adj[4][2] = {{1, 8}, {6, 15}, {48, 57}, {55, 62}};
    for (i = 0; i < 4; i++) {
      u8 c = b[corners[i]];
      if (c != CELL_EMPTY) {
        s32 bonus = (c == rootPlayer) ? 35 : -35;
        if (b[adj[i][0]] == c)
          score += bonus;
        if (b[adj[i][1]] == c)
          score += bonus;
      }
    }
  }

  if (!fastEval) {
    s16 myMob = (s16)reversi_count_legal(b, rootPlayer, NULL);
    s16 opMob = (s16)reversi_count_legal(b, opp, NULL);
    score += (s32)(myMob - opMob) * 6;
  }
  return score;
}

static void sort_moves(u8 *moves, u8 count) {
  u8 i, j;
  for (i = 1; i < count; i++) {
    u8 key = moves[i];
    s16 kw = POS_WEIGHTS[key];
    j = i;
    while (j > 0 && POS_WEIGHTS[moves[j - 1]] < kw) {
      moves[j] = moves[j - 1];
      j--;
    }
    moves[j] = key;
  }
}

static s32 alphabeta(const u8 *b, u8 player, u8 rootPlayer, u8 depth, s32 alpha,
                     s32 beta, bool endgame, bool shogun, bool fastEval) {
  u8 moves[BOARD_SIZE];
  u8 cnt;
  u8 i;

  if (depth == 0) {
    return evaluate_board(b, rootPlayer, endgame, shogun, fastEval);
  }

  cnt = reversi_count_legal(b, player, moves);
  if (cnt == 0) {
    u8 opp = opp_of(player);
    if (reversi_count_legal(b, opp, NULL) == 0) {
      return evaluate_board(b, rootPlayer, TRUE, FALSE, TRUE);
    }
    return alphabeta(b, opp, rootPlayer, (u8)(depth - 1), alpha, beta, endgame,
                     shogun, fastEval);
  }

  if (depth >= 2)
    sort_moves(moves, cnt);

  if (player == rootPlayer) {
    s32 best = -1000000L;
    for (i = 0; i < cnt; i++) {
      u8 nb[BOARD_SIZE];
      u8 k;
      s32 val;
      for (k = 0; k < BOARD_SIZE; k++)
        nb[k] = b[k];
      apply_fast(nb, moves[i], player);
      val = alphabeta(nb, opp_of(player), rootPlayer, (u8)(depth - 1), alpha,
                      beta, endgame, shogun, fastEval);
      if (val > best)
        best = val;
      if (best > alpha)
        alpha = best;
      if (alpha >= beta)
        break;
    }
    return best;
  } else {
    s32 best = 1000000L;
    for (i = 0; i < cnt; i++) {
      u8 nb[BOARD_SIZE];
      u8 k;
      s32 val;
      for (k = 0; k < BOARD_SIZE; k++)
        nb[k] = b[k];
      apply_fast(nb, moves[i], player);
      val = alphabeta(nb, opp_of(player), rootPlayer, (u8)(depth - 1), alpha,
                      beta, endgame, shogun, fastEval);
      if (val < best)
        best = val;
      if (best < beta)
        beta = best;
      if (alpha >= beta)
        break;
    }
    return best;
  }
}

u8 ai_choose_move(const u8 *b, u8 player, u8 level, const u8 *histPos,
                  u8 histLen, u32 *rngSeed) {
  u8 moves[BOARD_SIZE];
  u8 cnt = reversi_count_legal(b, player, moves);
  u8 empty = 0;
  u8 i;
  u8 bestMove;
  s32 bestScore = -1000000L;
  u8 depth = 1;
  bool endgame = FALSE;
  bool shogun = (level >= 5);

  if (cnt == 0)
    return 255;
  if (cnt == 1)
    return moves[0];

  if (level >= 3) {
    u8 book = ai_book_lookup(b, player, histPos, histLen);
    if (book < BOARD_SIZE)
      return book;
  }

  for (i = 0; i < BOARD_SIZE; i++) {
    if (b[i] == CELL_EMPTY)
      empty++;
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

  if (level == 2)
    depth = 1;
  else if (level == 3)
    depth = 2;
  else if (level == 4) {
    depth = (empty <= 8) ? 4 : 3;
    endgame = (empty <= 8);
  } else {
    depth = (empty <= 9) ? 5 : 3;
    endgame = (empty <= 9);
  }

  sort_moves(moves, cnt);
  bestMove = moves[0];
  for (i = 0; i < cnt; i++) {
    u8 nb[BOARD_SIZE];
    u8 k;
    s32 sc;
    for (k = 0; k < BOARD_SIZE; k++)
      nb[k] = b[k];
    apply_fast(nb, moves[i], player);
    sc = alphabeta(nb, opp_of(player), player, (u8)(depth - 1), -1000000L,
                   1000000L, endgame, shogun, (depth >= 2));
    if (sc > bestScore) {
      bestScore = sc;
      bestMove = moves[i];
    }
  }
  return bestMove;
}
