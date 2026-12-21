#include "save.h"
#include "audio.h"
#include "sram.h"
#include "themes.h"

#define SAVE_MAGIC_0 'R'
#define SAVE_MAGIC_1 'E'
#define SAVE_MAGIC_2 'V'
#define SAVE_MAGIC_3 '4'

#define SRAM_SUSPEND_OFF 128
#define SUSP_MAGIC_0 'S'
#define SUSP_MAGIC_1 'U'
#define SUSP_MAGIC_2 'S'
#define SUSP_MAGIC_3 '1'

SaveData saveData;
static bool suspendValid = FALSE;
static u8 suspMode = 0;
static u8 suspAiLvl = 2;
static u16 suspBlk = 2;
static u16 suspWht = 2;
static SuspendData suspScratch;

static void save_set_defaults(void) {
  u8 i;
  for (i = 0; i < AI_LEVELS; i++) {
    saveData.wins[i] = 0;
    saveData.losses[i] = 0;
    saveData.draws[i] = 0;
  }
  saveData.soundEnabled = 1;
  saveData.hintsEnabled = 1;
  saveData.themeIndex = DEFAULT_THEME_INDEX;
  saveData.bgmIndex = 1;
  saveData.tourneyCleared = 0;
  saveData.puzzlesClearedMask = 0;
  saveData.elo = 1200;
  saveData.winStreak = 0;
  saveData.bestStreak = 0;
  saveData.unlockedRivalsMask = 0x03;
  saveData.discSkin = 0;
}

static u16 compute_checksum(const SaveData *d) {
  u16 sum = 0x5245;
  u8 i;
  for (i = 0; i < AI_LEVELS; i++) {
    sum = (u16)(sum + d->wins[i] * 3 + d->losses[i] * 5 + d->draws[i] * 7 + i);
  }
  sum += (u16)(d->soundEnabled << 4);
  sum += (u16)(d->hintsEnabled << 5);
  sum += (u16)(d->themeIndex << 6);
  sum += (u16)(d->bgmIndex << 8);
  sum += (u16)(d->tourneyCleared << 7);
  sum += d->puzzlesClearedMask;
  sum += d->elo;
  sum += (u16)(d->winStreak << 3);
  sum += (u16)(d->bestStreak << 5);
  sum += (u16)(d->unlockedRivalsMask << 9);
  sum += (u16)(d->discSkin << 11);
  return sum;
}

static u16 sram_read_u16(u32 off) {
  u16 hi = SRAM_readByte(off);
  u16 lo = SRAM_readByte(off + 1);
  return (u16)((hi << 8) | lo);
}

static void sram_write_u16(u32 off, u16 val) {
  SRAM_writeByte(off, (u8)(val >> 8));
  SRAM_writeByte(off + 1, (u8)(val & 0xFF));
}

static u32 sram_read_u32(u32 off) {
  u32 b0 = SRAM_readByte(off);
  u32 b1 = SRAM_readByte(off + 1);
  u32 b2 = SRAM_readByte(off + 2);
  u32 b3 = SRAM_readByte(off + 3);
  return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

static void sram_write_u32(u32 off, u32 val) {
  SRAM_writeByte(off, (u8)(val >> 24));
  SRAM_writeByte(off + 1, (u8)((val >> 16) & 0xFF));
  SRAM_writeByte(off + 2, (u8)((val >> 8) & 0xFF));
  SRAM_writeByte(off + 3, (u8)(val & 0xFF));
}

static u16 compute_suspend_checksum(const SuspendData *s) {
  u16 sum = 0x5355;
  u16 i;
  sum = (u16)(sum + s->gameMode * 3 + s->aiLevel * 5 + s->tourneyStage * 7 +
              s->puzzleIndex * 11);
  sum = (u16)(sum + s->puzzleMovesLeft * 13 + s->humanColor * 17 +
              s->startOpt * 19 + s->timeOpt * 23);
  sum = (u16)(sum + s->currentPlayer * 29 + s->lastMove * 31 +
              s->cursorRow * 37 + s->cursorCol * 41);
  sum = (u16)(sum + s->shieldPos * 43 + s->shieldOwner * 47 +
              s->arcadeSkill * 53 + s->skillUsed * 59);
  sum = (u16)(sum + s->consecutivePasses * 61 + s->bestFlipCount * 67 +
              s->bestFlipMove * 71 + s->historyLen * 73);
  sum = (u16)(sum + (u16)(s->timeBlack & 0xFFFF) + (u16)(s->timeBlack >> 16));
  sum = (u16)(sum + (u16)(s->timeWhite & 0xFFFF) + (u16)(s->timeWhite >> 16));
  for (i = 0; i < 64; i++) {
    sum = (u16)(sum + (u16)s->board[i] * (i + 1));
    sum = (u16)(sum + (u16)s->startBoard[i] * 3);
    sum = (u16)(sum + (u16)s->bonusMask[i] * 5);
    sum = (u16)(sum + (u16)s->historyPos[i] * 7);
    sum = (u16)(sum + (u16)s->historyPlayer[i] * 11);
    sum = (u16)(sum + (u16)(u8)s->scoreDiffHist[i] * 13);
  }
  return sum;
}

static void cache_suspend_summary(const SuspendData *s) {
  u16 cb = 0, cw = 0;
  u8 i;
  for (i = 0; i < 64; i++) {
    u8 bonus = (s->gameMode == 3 && s->bonusMask[i]) ? 2 : 1;
    if (s->board[i] == 1)
      cb += bonus;
    else if (s->board[i] == 2)
      cw += bonus;
  }
  suspMode = s->gameMode;
  suspAiLvl = (s->gameMode == 1) ? (u8)(s->tourneyStage + 1) : s->aiLevel;
  suspBlk = cb;
  suspWht = cw;
  suspendValid = TRUE;
}

void save_load(void) {
  u8 m0, m1, m2, m3;
  u32 off = 0;
  u8 i;
  u16 stored, calc;

  save_set_defaults();

  SRAM_enableRO();
  m0 = SRAM_readByte(off++);
  m1 = SRAM_readByte(off++);
  m2 = SRAM_readByte(off++);
  m3 = SRAM_readByte(off++);
  if (m0 == SAVE_MAGIC_0 && m1 == SAVE_MAGIC_1 && m2 == SAVE_MAGIC_2 &&
      m3 == SAVE_MAGIC_3) {
    for (i = 0; i < AI_LEVELS; i++) {
      saveData.wins[i] = sram_read_u16(off);
      off += 2;
      saveData.losses[i] = sram_read_u16(off);
      off += 2;
      saveData.draws[i] = sram_read_u16(off);
      off += 2;
    }
    saveData.soundEnabled = SRAM_readByte(off++) ? 1 : 0;
    saveData.hintsEnabled = SRAM_readByte(off++) ? 1 : 0;
    saveData.themeIndex = SRAM_readByte(off++);
    if (saveData.themeIndex >= NUM_THEMES)
      saveData.themeIndex = DEFAULT_THEME_INDEX;
    saveData.bgmIndex = SRAM_readByte(off++);
    if (saveData.bgmIndex >= NUM_GAME_BGMS)
      saveData.bgmIndex = 1;
    saveData.tourneyCleared = SRAM_readByte(off++) ? 1 : 0;
    saveData.puzzlesClearedMask = sram_read_u16(off);
    off += 2;
    saveData.elo = sram_read_u16(off);
    off += 2;
    if (saveData.elo < 800 || saveData.elo > 2400)
      saveData.elo = 1200;
    saveData.winStreak = SRAM_readByte(off++);
    saveData.bestStreak = SRAM_readByte(off++);
    saveData.unlockedRivalsMask = SRAM_readByte(off++) | 0x03;
    saveData.discSkin = SRAM_readByte(off++);
    if (saveData.discSkin >= NUM_DISC_SKINS)
      saveData.discSkin = 0;
    stored = sram_read_u16(off);
    SRAM_disable();

    calc = compute_checksum(&saveData);
    if (stored != calc) {
      save_set_defaults();
    }
  } else {
    SRAM_disable();
  }

  suspendValid = FALSE;
  save_suspend_load(&suspScratch);
}

void save_store(void) {
  u32 off = 0;
  u8 i;
  u16 sum = compute_checksum(&saveData);

  SRAM_enable();
  SRAM_writeByte(off++, SAVE_MAGIC_0);
  SRAM_writeByte(off++, SAVE_MAGIC_1);
  SRAM_writeByte(off++, SAVE_MAGIC_2);
  SRAM_writeByte(off++, SAVE_MAGIC_3);
  for (i = 0; i < AI_LEVELS; i++) {
    sram_write_u16(off, saveData.wins[i]);
    off += 2;
    sram_write_u16(off, saveData.losses[i]);
    off += 2;
    sram_write_u16(off, saveData.draws[i]);
    off += 2;
  }
  SRAM_writeByte(off++, saveData.soundEnabled);
  SRAM_writeByte(off++, saveData.hintsEnabled);
  SRAM_writeByte(off++, saveData.themeIndex);
  SRAM_writeByte(off++, saveData.bgmIndex);
  SRAM_writeByte(off++, saveData.tourneyCleared);
  sram_write_u16(off, saveData.puzzlesClearedMask);
  off += 2;
  sram_write_u16(off, saveData.elo);
  off += 2;
  SRAM_writeByte(off++, saveData.winStreak);
  SRAM_writeByte(off++, saveData.bestStreak);
  SRAM_writeByte(off++, saveData.unlockedRivalsMask);
  SRAM_writeByte(off++, saveData.discSkin);
  sram_write_u16(off, sum);
  SRAM_disable();
}

const char *save_rank_name(u16 elo) {
  if (elo >= 1800)
    return "GRANDMSTR";
  if (elo >= 1550)
    return "MASTER";
  if (elo >= 1350)
    return "EXPERT";
  if (elo >= 1150)
    return "CLUB";
  return "NOVICE";
}

void save_record_match(u8 aiLevel, s8 outcome) {
  static const u16 RIVAL_ELO[AI_LEVELS] = {1000, 1200, 1400, 1600, 1850};
  s32 diff;
  s32 expected100;
  s32 actual100;
  s32 newElo;
  u8 idx;

  if (aiLevel < 1)
    aiLevel = 1;
  if (aiLevel > AI_LEVELS)
    aiLevel = AI_LEVELS;
  idx = (u8)(aiLevel - 1);

  diff = (s32)RIVAL_ELO[idx] - (s32)saveData.elo;
  expected100 = 50 - (diff / 16);
  if (expected100 < 10)
    expected100 = 10;
  if (expected100 > 90)
    expected100 = 90;

  actual100 = (outcome > 0) ? 100 : ((outcome == 0) ? 50 : 0);
  newElo = (s32)saveData.elo + ((32 * (actual100 - expected100)) / 100);
  if (newElo < 800)
    newElo = 800;
  if (newElo > 2400)
    newElo = 2400;
  saveData.elo = (u16)newElo;

  if (outcome > 0) {
    if (saveData.winStreak < 255)
      saveData.winStreak++;
    if (saveData.winStreak > saveData.bestStreak) {
      saveData.bestStreak = saveData.winStreak;
    }
    saveData.unlockedRivalsMask |= (u8)(1U << idx);
  } else if (outcome < 0) {
    saveData.winStreak = 0;
  }
  save_store();
}

bool save_has_suspend(void) { return suspendValid; }

bool save_suspend_peek(u8 *outMode, u8 *outAiLvl, u16 *outBlk, u16 *outWht) {
  if (!suspendValid)
    return FALSE;
  if (outMode)
    *outMode = suspMode;
  if (outAiLvl)
    *outAiLvl = suspAiLvl;
  if (outBlk)
    *outBlk = suspBlk;
  if (outWht)
    *outWht = suspWht;
  return TRUE;
}

void save_suspend_store(const SuspendData *s) {
  u32 off = SRAM_SUSPEND_OFF;
  u16 sum = compute_suspend_checksum(s);
  u8 i;

  SRAM_enable();
  SRAM_writeByte(off++, SUSP_MAGIC_0);
  SRAM_writeByte(off++, SUSP_MAGIC_1);
  SRAM_writeByte(off++, SUSP_MAGIC_2);
  SRAM_writeByte(off++, SUSP_MAGIC_3);
  SRAM_writeByte(off++, s->gameMode);
  SRAM_writeByte(off++, s->aiLevel);
  SRAM_writeByte(off++, s->tourneyStage);
  SRAM_writeByte(off++, s->puzzleIndex);
  SRAM_writeByte(off++, s->puzzleMovesLeft);
  SRAM_writeByte(off++, s->humanColor);
  SRAM_writeByte(off++, s->startOpt);
  SRAM_writeByte(off++, s->timeOpt);
  SRAM_writeByte(off++, s->currentPlayer);
  SRAM_writeByte(off++, s->lastMove);
  SRAM_writeByte(off++, s->cursorRow);
  SRAM_writeByte(off++, s->cursorCol);
  SRAM_writeByte(off++, s->shieldPos);
  SRAM_writeByte(off++, s->shieldOwner);
  SRAM_writeByte(off++, s->arcadeSkill);
  SRAM_writeByte(off++, s->skillUsed);
  SRAM_writeByte(off++, s->consecutivePasses);
  SRAM_writeByte(off++, s->bestFlipCount);
  SRAM_writeByte(off++, s->bestFlipMove);
  SRAM_writeByte(off++, s->historyLen);
  sram_write_u32(off, s->timeBlack);
  off += 4;
  sram_write_u32(off, s->timeWhite);
  off += 4;
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, s->board[i]);
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, s->startBoard[i]);
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, s->bonusMask[i]);
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, s->historyPos[i]);
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, s->historyPlayer[i]);
  for (i = 0; i < 64; i++)
    SRAM_writeByte(off++, (u8)s->scoreDiffHist[i]);
  sram_write_u16(off, sum);
  SRAM_disable();

  cache_suspend_summary(s);
}

bool save_suspend_load(SuspendData *out) {
  u32 off = SRAM_SUSPEND_OFF;
  u8 m0, m1, m2, m3;
  u8 i;
  u16 stored, calc;

  SRAM_enableRO();
  m0 = SRAM_readByte(off++);
  m1 = SRAM_readByte(off++);
  m2 = SRAM_readByte(off++);
  m3 = SRAM_readByte(off++);
  if (m0 != SUSP_MAGIC_0 || m1 != SUSP_MAGIC_1 || m2 != SUSP_MAGIC_2 ||
      m3 != SUSP_MAGIC_3) {
    SRAM_disable();
    suspendValid = FALSE;
    return FALSE;
  }
  out->gameMode = SRAM_readByte(off++);
  out->aiLevel = SRAM_readByte(off++);
  out->tourneyStage = SRAM_readByte(off++);
  out->puzzleIndex = SRAM_readByte(off++);
  out->puzzleMovesLeft = SRAM_readByte(off++);
  out->humanColor = SRAM_readByte(off++);
  out->startOpt = SRAM_readByte(off++);
  out->timeOpt = SRAM_readByte(off++);
  out->currentPlayer = SRAM_readByte(off++);
  out->lastMove = SRAM_readByte(off++);
  out->cursorRow = SRAM_readByte(off++);
  out->cursorCol = SRAM_readByte(off++);
  out->shieldPos = SRAM_readByte(off++);
  out->shieldOwner = SRAM_readByte(off++);
  out->arcadeSkill = SRAM_readByte(off++);
  out->skillUsed = SRAM_readByte(off++);
  out->consecutivePasses = SRAM_readByte(off++);
  out->bestFlipCount = SRAM_readByte(off++);
  out->bestFlipMove = SRAM_readByte(off++);
  out->historyLen = SRAM_readByte(off++);
  out->timeBlack = sram_read_u32(off);
  off += 4;
  out->timeWhite = sram_read_u32(off);
  off += 4;
  for (i = 0; i < 64; i++)
    out->board[i] = SRAM_readByte(off++);
  for (i = 0; i < 64; i++)
    out->startBoard[i] = SRAM_readByte(off++);
  for (i = 0; i < 64; i++)
    out->bonusMask[i] = SRAM_readByte(off++);
  for (i = 0; i < 64; i++)
    out->historyPos[i] = SRAM_readByte(off++);
  for (i = 0; i < 64; i++)
    out->historyPlayer[i] = SRAM_readByte(off++);
  for (i = 0; i < 64; i++)
    out->scoreDiffHist[i] = (s8)SRAM_readByte(off++);
  stored = sram_read_u16(off);
  SRAM_disable();

  calc = compute_suspend_checksum(out);
  if (stored != calc || out->gameMode > 4 || out->historyLen > 64) {
    suspendValid = FALSE;
    return FALSE;
  }
  cache_suspend_summary(out);
  return TRUE;
}

void save_suspend_clear(void) {
  SRAM_enable();
  SRAM_writeByte(SRAM_SUSPEND_OFF, 0);
  SRAM_writeByte(SRAM_SUSPEND_OFF + 1, 0);
  SRAM_writeByte(SRAM_SUSPEND_OFF + 2, 0);
  SRAM_writeByte(SRAM_SUSPEND_OFF + 3, 0);
  SRAM_disable();
  suspendValid = FALSE;
}

void save_reset_all(void) {
  save_set_defaults();
  save_store();
  save_suspend_clear();
}
