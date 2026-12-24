#ifndef REVERSI_H
#define REVERSI_H

#include "genesis.h"

#define CELL_EMPTY 0
#define CELL_BLACK 1
#define CELL_WHITE 2
#define CELL_BLOCKED 3

#define BOARD_SIZE 64
#define MAX_FLIPS 18
#define UNDO_STACK_SIZE 4
#define MAX_FX 4

typedef enum {
  SMODE_SPLASH = 0,
  SMODE_TITLE,
  SMODE_VS,
  SMODE_PLAYING,
  SMODE_PAUSED,
  SMODE_GAMEOVER,
  SMODE_REPLAY,
  SMODE_GALLERY,
  SMODE_JUKEBOX,
  SMODE_SAVEDATA
} ScreenMode;

typedef enum {
  GMODE_1P = 0,
  GMODE_TOURNEY,
  GMODE_PUZZLE,
  GMODE_ARCADE,
  GMODE_2P,
  GMODE_DEMO,
  GMODE_GALLERY,
  GMODE_JUKEBOX,
  GMODE_SAVEDATA,
  GMODE_CONTINUE,
  GMODE_SETTINGS,
} GameMode;

typedef enum { SKILL_SHIELD = 0, SKILL_SWAP, SKILL_SMASH } ArcadeSkill;

typedef enum { MOOD_IDLE = 0, MOOD_THINK, MOOD_SHOCK, MOOD_SMUG } RivalMood;

typedef enum { START_STD = 0, START_XOT, START_HANDICAP } StartOption;

typedef enum { TIME_NONE = 0, TIME_5MIN, TIME_15MIN, TIME_30MIN } TimeOption;

typedef enum {
  STATUS_NONE = 0,
  STATUS_YOUR_TURN,
  STATUS_CPU_THINK,
  STATUS_PASS,
  STATUS_HURRY,
  STATUS_UNDO_OK,
  STATUS_NO_UNDO,
  STATUS_INVALID,
  STATUS_CORNER,
  STATUS_NICE_FLIP,
  STATUS_COACH,
  STATUS_PUZ_SOLVED,
  STATUS_PUZ_FAIL,
  STATUS_TIME_OVER,
  STATUS_BLACK_WIN,
  STATUS_WHITE_WIN,
  STATUS_DRAW,
  STATUS_BONUS_2X,
  STATUS_SHIELDED,
  STATUS_SWAPPED,
  STATUS_SMASHED,
  STATUS_NO_SKILL
} StatusMsg;

typedef struct {
  bool active;
  u8 pos;
  u8 fromColor;
  u8 toColor;
  u8 delay;
  u8 tick;
  u8 frame; /* 0..12 */
} FlipAnim;

typedef struct {
  bool active;
  u8 pos;
  u8 color;
  u8 step; /* 0..3 */
} PlaceAnim;

typedef enum { FX_BURST = 0, FX_CRIT, FX_FIREWORK } FxKind;

typedef struct {
  bool active;
  FxKind kind;
  u8 pos;
  u8 frame; /* 0..7 */
  u8 tick;
} FxBurst;

typedef struct {
  u8 board[BOARD_SIZE];
  u8 currentPlayer;
  u8 lastMove;
  u32 timeFrames[3];
  bool skillUsed;
  u8 chargesLeft;
  u8 shieldPos;
  u8 shieldOwner;
  u8 historyLen, bestFlipCount, bestFlipMove, skillCount;
  bool valid;
} UndoSnapshot;

typedef enum {
  STANDARD,
  BLITZ,
  SURVIVAL,
  RUSH,
  BOSS,
  CAMPAIGN,
  CUSTOM,
  PRACTICE
} Challenge;

#define HOME_SETTINGS (GMODE_CONTINUE + CUSTOM + 1)
#define HOME_COUNT (HOME_SETTINGS + 1)

typedef struct {
  Challenge challenge;
  bool setup, confirmDefaults, danger, bossUsed, slowFinish;
  u8 blocks, charges, stage, chapter;
  u32 runFrames;
  const char *coachReason;
  ScreenMode screen;
  GameMode gameMode;
  u8 resumedSlot;
  u8 aiLevel;      /* 1..5 */
  u8 tourneyStage; /* 0..3 */
  u8 puzzleIndex;  /* 0..11 */
  u8 puzzleMovesLeft;
  bool puzzleSolved;
  u8 humanColor; /* CELL_BLACK or CELL_WHITE */
  StartOption startOpt;
  TimeOption timeOpt;

  u8 board[BOARD_SIZE];
  u8 legalMask[BOARD_SIZE];
  u8 previewMask[BOARD_SIZE];
  u8 bonusMask[BOARD_SIZE];
  u8 legalCount;
  u8 currentPlayer;
  u8 lastMove; /* 0..63, or 255 if none */
  u8 cursorRow;
  u8 cursorCol;
  u8 coachPos;  /* 0..63, or 255 if none */
  u8 shieldPos; /* 0..63, or 255 if none */
  u8 shieldOwner;
  ArcadeSkill arcadeSkill;
  bool skillUsed;
  u8 chargesLeft;

  u16 countBlack;
  u16 countWhite;
  u32 timeFrames[3];
  bool hurryPlayed[3];

  u8 consecutivePasses;
  u16 aiThinkFrames;
  StatusMsg status;
  u8 statusFrames;
  u8 lastFlipCount;
  u8 winner;
  bool boardDirty;

  /* Rival portrait & VS splash */
  RivalMood rivalMood;
  u8 rivalMoodFrames;
  u16 vsFrames;
  u16 splashFrames;

  /* Turning point & momentum */
  u8 bestFlipCount;
  u8 bestFlipMove;
  s8 scoreDiffHist[BOARD_SIZE];

  /* Visual juice */
  u8 shakeFrames;
  u8 winCelebFrames;
  FxBurst fx[MAX_FX];

  FlipAnim flips[MAX_FLIPS];
  PlaceAnim placeAnim;
  bool animatingFlips;

  UndoSnapshot undoStack[UNDO_STACK_SIZE];
  u8 undoCount;
  u8 undoHead;

  /* Full Match History & Instant Replay */
  u8 startBoard[BOARD_SIZE];
  u8 historyPos[BOARD_SIZE];
  u8 historyPlayer[BOARD_SIZE];
  u8 historyLen;
  u8 replayIndex;
  bool replayAuto;
  u8 replayTick;
  bool replayAnalysisValid;
  u8 replayBestMove;
  s16 replayEvalSwing;

  u32 rngSeed;
} ReversiState;

extern ReversiState gGame;

void reversi_retry(void);
u8 reversi_home_index(void);
void reversi_init(void);
void reversi_start_match(void);
void reversi_begin_from_vs(void);
u8 reversi_get_flips(const u8 *b, u8 pos, u8 player, u8 *outFlips);
u8 reversi_count_legal(const u8 *b, u8 player, u8 *outMoves);
void reversi_update_preview(void);
bool reversi_try_human_move(u8 pos);
bool reversi_use_skill(void);
bool reversi_undo_locked(void);
bool reversi_undo(void);
void reversi_request_coach(void);
void reversi_start_replay(void);
void reversi_replay_step(s8 delta);
bool reversi_analyze_replay_move(void);
void reversi_step(void);
bool reversi_is_human_turn(void);
bool reversi_suspend_match(void);
bool reversi_resume_match(void);
bool reversi_resume_match_slot(u8 slot);
bool reversi_save_replay_bookmark(u8 *outSlot);
bool reversi_load_replay_bookmark(u8 slot);
u8 reversi_active_ai_level(void);
u16 reversi_fps(void);

#endif /* REVERSI_H */
