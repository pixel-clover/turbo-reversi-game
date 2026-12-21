#include "audio.h"
#include <genesis.h>

/* YM2612 NTSC F-numbers for 12-tone equal temperament (octaves 0..7) */
static const u16 FM_FNUM[12] = {644, 681, 722,  765,  810,  858,
                                910, 964, 1021, 1081, 1146, 1214};

#define NOTE_REST 0xFF
#define N(oct, semi) ((u8)(((oct) * 12) + (semi)))

/* Semitone helpers */
enum {
  SEMI_C = 0,
  SEMI_CS,
  SEMI_D,
  SEMI_DS,
  SEMI_E,
  SEMI_F,
  SEMI_FS,
  SEMI_G,
  SEMI_GS,
  SEMI_A,
  SEMI_AS,
  SEMI_B
};

typedef struct {
  u8 alg;
  u8 fb;
  u8 pan;
  u8 dt[4];
  u8 mul[4];
  u8 tl[4];
  u8 rs[4];
  u8 ar[4];
  u8 dr[4];
  u8 sr[4];
  u8 sl[4];
  u8 rr[4];
} FmPatch;

/* Operator register offsets for YM2612 channels */
static const u8 SL_OFF[4] = {0, 8, 4, 12};

/* Ch 0: Warm Electric Piano / Rhodes (Alg 5: Op1 modulates Op2,3,4; gentle bell
 * attack) */
static const FmPatch PATCH_RHODES = {.alg = 5,
                                     .fb = 4,
                                     .pan = 0xC0,
                                     .dt = {0, 0, 7, 1},
                                     .mul = {1, 1, 2, 1},
                                     .tl = {24, 16, 19, 14},
                                     .rs = {1, 1, 1, 1},
                                     .ar = {31, 30, 31, 30},
                                     .dr = {12, 8, 11, 7},
                                     .sr = {4, 3, 4, 3},
                                     .sl = {4, 3, 4, 3},
                                     .rr = {6, 7, 7, 7}};

/* Ch 1: Mellow String / Pad (Alg 2, soft attack, slow release, panned Left
 * 0x80) */
static const FmPatch PATCH_PAD = {.alg = 2,
                                  .fb = 5,
                                  .pan = 0x80,
                                  .dt = {1, 7, 2, 0},
                                  .mul = {1, 1, 2, 1},
                                  .tl = {32, 30, 26, 20},
                                  .rs = {0, 0, 0, 0},
                                  .ar = {14, 15, 16, 13},
                                  .dr = {4, 5, 5, 3},
                                  .sr = {2, 2, 2, 2},
                                  .sl = {2, 2, 2, 2},
                                  .rr = {4, 4, 4, 5}};

/* Ch 2: Upright Acoustic Bass (Alg 0, warm plucked low-end, center) */
static const FmPatch PATCH_BASS = {.alg = 0,
                                   .fb = 5,
                                   .pan = 0xC0,
                                   .dt = {0, 0, 0, 0},
                                   .mul = {1, 2, 1, 1},
                                   .tl = {32, 24, 22, 11},
                                   .rs = {1, 1, 1, 1},
                                   .ar = {31, 31, 31, 31},
                                   .dr = {14, 11, 10, 8},
                                   .sr = {5, 4, 4, 4},
                                   .sl = {4, 3, 3, 3},
                                   .rr = {7, 7, 7, 8}};

/* Ch 4 (Part 1 Ch 0): Shimmering Vibraphone / Bell (Alg 4, panned Right 0x40)
 */
static const FmPatch PATCH_VIBES = {.alg = 4,
                                    .fb = 3,
                                    .pan = 0x40,
                                    .dt = {1, 0, 7, 0},
                                    .mul = {4, 1, 2, 1},
                                    .tl = {28, 17, 30, 17},
                                    .rs = {1, 1, 1, 1},
                                    .ar = {31, 31, 31, 31},
                                    .dr = {13, 9, 12, 9},
                                    .sr = {4, 3, 4, 3},
                                    .sl = {5, 4, 5, 4},
                                    .rr = {6, 7, 6, 7}};

/* Ch 5 (Part 1 Ch 1) SFX Voice A: Crisp Wood Clack / Stone Thock */
static const FmPatch PATCH_WOOD_CLACK = {.alg = 0,
                                         .fb = 6,
                                         .pan = 0xC0,
                                         .dt = {0, 2, 0, 0},
                                         .mul = {5, 3, 2, 1},
                                         .tl = {16, 18, 14, 8},
                                         .rs = {2, 2, 2, 2},
                                         .ar = {31, 31, 31, 31},
                                         .dr = {22, 20, 19, 18},
                                         .sr = {12, 11, 10, 10},
                                         .sl = {8, 7, 7, 7},
                                         .rr = {12, 12, 12, 12}};

/* Ch 5 (Part 1 Ch 1) SFX Voice B: Resonant Marimba / Mallet */
static const FmPatch PATCH_MARIMBA = {.alg = 4,
                                      .fb = 2,
                                      .pan = 0xC0,
                                      .dt = {0, 0, 1, 0},
                                      .mul = {4, 1, 2, 1},
                                      .tl = {20, 10, 24, 10},
                                      .rs = {1, 1, 1, 1},
                                      .ar = {31, 31, 31, 31},
                                      .dr = {18, 14, 16, 14},
                                      .sr = {8, 6, 7, 6},
                                      .sl = {6, 5, 6, 5},
                                      .rr = {9, 9, 9, 9}};

/* Ch 5 (Part 1 Ch 1) SFX Voice C: Bright Chime / Fanfare Brass */
static const FmPatch PATCH_CHIME_BRASS = {.alg = 4,
                                          .fb = 6,
                                          .pan = 0xC0,
                                          .dt = {1, 0, 7, 0},
                                          .mul = {2, 1, 1, 1},
                                          .tl = {20, 9, 22, 9},
                                          .rs = {1, 1, 1, 1},
                                          .ar = {30, 30, 30, 30},
                                          .dr = {10, 6, 10, 6},
                                          .sr = {2, 2, 2, 2},
                                          .sl = {3, 2, 3, 2},
                                          .rr = {6, 6, 6, 6}};

/* Ch 6 (Part 1 Ch 2) Percussion A: Punchy FM Kick */
static const FmPatch PATCH_KICK = {.alg = 0,
                                   .fb = 7,
                                   .pan = 0xC0,
                                   .dt = {0, 0, 0, 0},
                                   .mul = {1, 1, 1, 1},
                                   .tl = {14, 16, 18, 12},
                                   .rs = {2, 2, 2, 2},
                                   .ar = {31, 31, 31, 31},
                                   .dr = {24, 22, 21, 19},
                                   .sr = {14, 12, 12, 12},
                                   .sl = {9, 9, 8, 8},
                                   .rr = {12, 12, 12, 12}};

/* Ch 6 (Part 1 Ch 2) Percussion B: Crisp FM Rimshot / Brush */
static const FmPatch PATCH_RIMSHOT = {.alg = 7,
                                      .fb = 7,
                                      .pan = 0xC0,
                                      .dt = {3, 5, 2, 7},
                                      .mul = {7, 11, 5, 3},
                                      .tl = {22, 24, 24, 20},
                                      .rs = {2, 2, 2, 2},
                                      .ar = {31, 31, 31, 31},
                                      .dr = {26, 26, 25, 24},
                                      .sr = {16, 16, 16, 16},
                                      .sl = {12, 12, 12, 12},
                                      .rr = {14, 14, 14, 14}};

/*
 * 64-step BGM_TITLE: Warm parlor lounge jazz (Cmaj7 -> Am7 -> Dm9 -> G13)
 */
static const u8 BGM_TITLE_MEL[64] = {
    N(4, SEMI_G), NOTE_REST,    N(4, SEMI_B), N(5, SEMI_D), N(5, SEMI_E),
    NOTE_REST,    N(5, SEMI_D), N(4, SEMI_B), N(4, SEMI_G), NOTE_REST,
    N(4, SEMI_E), NOTE_REST,    N(4, SEMI_G), N(4, SEMI_A), N(4, SEMI_B),
    NOTE_REST,    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_B), N(4, SEMI_A),
    N(4, SEMI_G), NOTE_REST,    N(4, SEMI_E), NOTE_REST,    N(4, SEMI_G),
    N(4, SEMI_A), N(4, SEMI_E), NOTE_REST,    N(4, SEMI_D), NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_A), N(5, SEMI_C), N(5, SEMI_E),
    NOTE_REST,    N(5, SEMI_D), N(5, SEMI_C), N(4, SEMI_A), NOTE_REST,
    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_A), N(4, SEMI_B), N(5, SEMI_C),
    NOTE_REST,    N(4, SEMI_B), NOTE_REST,    N(4, SEMI_A), N(4, SEMI_G),
    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_D), N(4, SEMI_G), N(4, SEMI_E),
    NOTE_REST,    N(4, SEMI_G), N(4, SEMI_B), N(5, SEMI_C), NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_TITLE_PAD[64] = {
    N(3, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_B), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(3, SEMI_F), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_F), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_TITLE_BAS[64] = {
    N(2, SEMI_C), NOTE_REST,    NOTE_REST,    N(2, SEMI_G), N(2, SEMI_C),
    NOTE_REST,    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_C), NOTE_REST,
    N(2, SEMI_E), NOTE_REST,    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_B),
    NOTE_REST,    N(2, SEMI_A), NOTE_REST,    NOTE_REST,    N(2, SEMI_E),
    N(2, SEMI_A), NOTE_REST,    N(2, SEMI_E), NOTE_REST,    N(2, SEMI_A),
    NOTE_REST,    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_E), NOTE_REST,
    N(2, SEMI_D), NOTE_REST,

    N(2, SEMI_D), NOTE_REST,    NOTE_REST,    N(2, SEMI_A), N(2, SEMI_D),
    NOTE_REST,    N(2, SEMI_A), NOTE_REST,    N(2, SEMI_D), NOTE_REST,
    N(2, SEMI_F), NOTE_REST,    N(2, SEMI_A), NOTE_REST,    N(3, SEMI_C),
    NOTE_REST,    N(2, SEMI_G), NOTE_REST,    NOTE_REST,    N(2, SEMI_D),
    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_B), NOTE_REST,    N(2, SEMI_G),
    NOTE_REST,    N(2, SEMI_D), NOTE_REST,    N(2, SEMI_C), NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_TITLE_VIB[64] = {
    NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_G), NOTE_REST, N(5, SEMI_B),
    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_D), NOTE_REST, N(5, SEMI_G),
    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_E),
    NOTE_REST, N(5, SEMI_G), NOTE_REST, N(5, SEMI_C), NOTE_REST, NOTE_REST,
    NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_A), NOTE_REST, NOTE_REST,
    NOTE_REST, NOTE_REST,

    NOTE_REST, N(5, SEMI_A), NOTE_REST, N(5, SEMI_C), NOTE_REST, N(5, SEMI_E),
    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_D), NOTE_REST, N(5, SEMI_A),
    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_F), NOTE_REST, N(5, SEMI_D),
    NOTE_REST, N(5, SEMI_F), NOTE_REST, N(5, SEMI_B), NOTE_REST, NOTE_REST,
    NOTE_REST, N(5, SEMI_G), NOTE_REST, N(5, SEMI_E), NOTE_REST, NOTE_REST,
    NOTE_REST, NOTE_REST};

/*
 * 64-step BGM_GAME_ZEN (~94 BPM): Tranquil D-minor Dorian ballad (Dm9 -> Bbmaj7
 * -> C6 -> Am7)
 */
static const u8 BGM_ZEN_MEL[64] = {
    N(4, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_C), NOTE_REST,
    N(4, SEMI_A), NOTE_REST, N(4, SEMI_F), NOTE_REST, NOTE_REST,    NOTE_REST,
    N(4, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST, N(4, SEMI_D), NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_F), NOTE_REST, N(4, SEMI_A), NOTE_REST,
    N(4, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(4, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, N(4, SEMI_A), NOTE_REST,
    N(5, SEMI_C), NOTE_REST, N(4, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    N(4, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, N(4, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_G), NOTE_REST, N(4, SEMI_E), NOTE_REST,
    N(4, SEMI_D), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_ZEN_PAD[64] = {
    N(3, SEMI_F), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_D), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_F), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(3, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_ZEN_BAS[64] = {
    N(2, SEMI_D),  NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST,
    N(2, SEMI_A),  NOTE_REST, N(2, SEMI_D), NOTE_REST, NOTE_REST,     NOTE_REST,
    N(2, SEMI_A),  NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_AS), NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_F),  NOTE_REST,
    N(2, SEMI_AS), NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_F),  NOTE_REST,
    NOTE_REST,     NOTE_REST,

    N(2, SEMI_C),  NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST,
    N(2, SEMI_G),  NOTE_REST, N(2, SEMI_C), NOTE_REST, NOTE_REST,     NOTE_REST,
    N(2, SEMI_G),  NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_A),  NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_E),  NOTE_REST,
    N(2, SEMI_A),  NOTE_REST, NOTE_REST,    NOTE_REST, N(2, SEMI_E),  NOTE_REST,
    NOTE_REST,     NOTE_REST};

static const u8 BGM_ZEN_VIB[64] = {
    NOTE_REST,    NOTE_REST, N(5, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_C), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(5, SEMI_D), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST,

    NOTE_REST,    NOTE_REST, N(5, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_C), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(4, SEMI_B), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST};

/*
 * 64-step BGM_GAME_BOSSA (~115 BPM): Calm tournament bossa-jazz (Fmaj7 -> Em7
 * -> Dm7 -> Cmaj7)
 */
static const u8 BGM_BOSSA_MEL[64] = {
    N(4, SEMI_A), NOTE_REST,    NOTE_REST,    N(5, SEMI_C), N(5, SEMI_E),
    NOTE_REST,    N(5, SEMI_D), NOTE_REST,    N(5, SEMI_C), NOTE_REST,
    N(4, SEMI_A), NOTE_REST,    N(4, SEMI_F), NOTE_REST,    NOTE_REST,
    NOTE_REST,    N(4, SEMI_G), NOTE_REST,    NOTE_REST,    N(4, SEMI_B),
    N(5, SEMI_D), NOTE_REST,    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_B),
    NOTE_REST,    N(4, SEMI_G), NOTE_REST,    N(4, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_A), N(5, SEMI_C), N(5, SEMI_D),
    NOTE_REST,    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_A), NOTE_REST,
    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_D), NOTE_REST,    N(4, SEMI_F),
    NOTE_REST,    N(4, SEMI_E), NOTE_REST,    N(4, SEMI_G), NOTE_REST,
    N(4, SEMI_B), NOTE_REST,    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_B),
    NOTE_REST,    N(4, SEMI_G), NOTE_REST,    N(4, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_BOSSA_PAD[64] = {
    N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_C), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_G), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_B), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(3, SEMI_F), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_BOSSA_BAS[64] = {
    N(2, SEMI_F), NOTE_REST,    NOTE_REST,    N(3, SEMI_C), N(2, SEMI_F),
    NOTE_REST,    N(3, SEMI_C), NOTE_REST,    N(2, SEMI_F), NOTE_REST,
    N(2, SEMI_A), NOTE_REST,    N(3, SEMI_C), NOTE_REST,    N(2, SEMI_A),
    NOTE_REST,    N(2, SEMI_E), NOTE_REST,    NOTE_REST,    N(2, SEMI_B),
    N(2, SEMI_E), NOTE_REST,    N(2, SEMI_B), NOTE_REST,    N(2, SEMI_E),
    NOTE_REST,    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_B), NOTE_REST,
    N(2, SEMI_G), NOTE_REST,

    N(2, SEMI_D), NOTE_REST,    NOTE_REST,    N(2, SEMI_A), N(2, SEMI_D),
    NOTE_REST,    N(2, SEMI_A), NOTE_REST,    N(2, SEMI_D), NOTE_REST,
    N(2, SEMI_F), NOTE_REST,    N(2, SEMI_A), NOTE_REST,    N(2, SEMI_F),
    NOTE_REST,    N(2, SEMI_C), NOTE_REST,    NOTE_REST,    N(2, SEMI_G),
    N(2, SEMI_C), NOTE_REST,    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_C),
    NOTE_REST,    N(2, SEMI_E), NOTE_REST,    N(2, SEMI_G), NOTE_REST,
    N(2, SEMI_E), NOTE_REST};

static const u8 BGM_BOSSA_VIB[64] = {
    NOTE_REST,    NOTE_REST,    N(5, SEMI_E), NOTE_REST,    NOTE_REST,
    N(5, SEMI_C), NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_A),
    NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_E), NOTE_REST,
    NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_D), NOTE_REST,
    NOTE_REST,    N(4, SEMI_B), NOTE_REST,    NOTE_REST,    NOTE_REST,
    N(5, SEMI_G), NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_D),
    NOTE_REST,    NOTE_REST,

    NOTE_REST,    NOTE_REST,    N(5, SEMI_C), NOTE_REST,    NOTE_REST,
    N(4, SEMI_A), NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_F),
    NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_C), NOTE_REST,
    NOTE_REST,    NOTE_REST,    NOTE_REST,    N(4, SEMI_B), NOTE_REST,
    NOTE_REST,    N(4, SEMI_G), NOTE_REST,    NOTE_REST,    NOTE_REST,
    N(5, SEMI_E), NOTE_REST,    NOTE_REST,    NOTE_REST,    N(5, SEMI_G),
    NOTE_REST,    NOTE_REST};

/*
 * 64-step BGM_GAME_SWING (~150 BPM): Upbeat jazz swing (Cmaj7 -> A7 -> Dm7 ->
 * G13)
 */
static const u8 BGM_SWING_MEL[64] = {
    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_B), N(5, SEMI_C),  N(5, SEMI_E),
    NOTE_REST,    N(5, SEMI_G), NOTE_REST,    N(5, SEMI_E),  NOTE_REST,
    N(5, SEMI_C), N(4, SEMI_A), N(4, SEMI_G), NOTE_REST,     NOTE_REST,
    NOTE_REST,    N(4, SEMI_A), NOTE_REST,    N(4, SEMI_CS), N(4, SEMI_E),
    N(4, SEMI_G), NOTE_REST,    N(4, SEMI_E), NOTE_REST,     N(4, SEMI_A),
    NOTE_REST,    N(4, SEMI_G), N(4, SEMI_F), N(4, SEMI_E),  NOTE_REST,
    NOTE_REST,    NOTE_REST,

    N(4, SEMI_F), NOTE_REST,    N(4, SEMI_A), N(5, SEMI_C),  N(5, SEMI_D),
    NOTE_REST,    N(5, SEMI_F), NOTE_REST,    N(5, SEMI_E),  NOTE_REST,
    N(5, SEMI_D), N(5, SEMI_C), N(4, SEMI_A), NOTE_REST,     NOTE_REST,
    NOTE_REST,    N(4, SEMI_B), NOTE_REST,    N(5, SEMI_D),  N(5, SEMI_F),
    N(5, SEMI_E), NOTE_REST,    N(5, SEMI_D), NOTE_REST,     N(5, SEMI_C),
    NOTE_REST,    N(4, SEMI_B), N(4, SEMI_G), N(5, SEMI_C),  NOTE_REST,
    NOTE_REST,    NOTE_REST};

static const u8 BGM_SWING_PAD[64] = {
    N(3, SEMI_E),  NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST, N(3, SEMI_B), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_G), NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_CS), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST,

    N(3, SEMI_F),  NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST, N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_F), NOTE_REST,
    NOTE_REST,     NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_B),  NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,     NOTE_REST};

static const u8 BGM_SWING_BAS[64] = {
    N(2, SEMI_C),  NOTE_REST, N(2, SEMI_E), NOTE_REST, N(2, SEMI_G), NOTE_REST,
    N(2, SEMI_A),  NOTE_REST, N(2, SEMI_G), NOTE_REST, N(2, SEMI_E), NOTE_REST,
    N(2, SEMI_D),  NOTE_REST, N(2, SEMI_C), NOTE_REST, N(2, SEMI_A), NOTE_REST,
    N(2, SEMI_CS), NOTE_REST, N(2, SEMI_E), NOTE_REST, N(2, SEMI_G), NOTE_REST,
    N(2, SEMI_A),  NOTE_REST, N(2, SEMI_G), NOTE_REST, N(2, SEMI_E), NOTE_REST,
    N(2, SEMI_CS), NOTE_REST,

    N(2, SEMI_D),  NOTE_REST, N(2, SEMI_F), NOTE_REST, N(2, SEMI_A), NOTE_REST,
    N(3, SEMI_C),  NOTE_REST, N(2, SEMI_A), NOTE_REST, N(2, SEMI_F), NOTE_REST,
    N(2, SEMI_D),  NOTE_REST, N(2, SEMI_F), NOTE_REST, N(2, SEMI_G), NOTE_REST,
    N(2, SEMI_B),  NOTE_REST, N(3, SEMI_D), NOTE_REST, N(3, SEMI_F), NOTE_REST,
    N(3, SEMI_D),  NOTE_REST, N(2, SEMI_B), NOTE_REST, N(2, SEMI_G), NOTE_REST,
    N(2, SEMI_D),  NOTE_REST};

static const u8 BGM_SWING_VIB[64] = {
    NOTE_REST, N(5, SEMI_G),  NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_G),
    NOTE_REST, N(5, SEMI_B),  NOTE_REST, N(5, SEMI_G), NOTE_REST, NOTE_REST,
    NOTE_REST, N(5, SEMI_E),  NOTE_REST, N(5, SEMI_G), NOTE_REST, N(5, SEMI_E),
    NOTE_REST, N(5, SEMI_CS), NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_G),
    NOTE_REST, N(5, SEMI_E),  NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_CS),
    NOTE_REST, N(5, SEMI_E),

    NOTE_REST, N(5, SEMI_A),  NOTE_REST, N(5, SEMI_F), NOTE_REST, N(5, SEMI_A),
    NOTE_REST, N(6, SEMI_C),  NOTE_REST, N(5, SEMI_A), NOTE_REST, NOTE_REST,
    NOTE_REST, N(5, SEMI_F),  NOTE_REST, N(5, SEMI_A), NOTE_REST, N(5, SEMI_B),
    NOTE_REST, N(5, SEMI_G),  NOTE_REST, N(5, SEMI_B), NOTE_REST, N(6, SEMI_D),
    NOTE_REST, N(5, SEMI_B),  NOTE_REST, NOTE_REST,    NOTE_REST, N(5, SEMI_G),
    NOTE_REST, N(5, SEMI_D)};

/*
 * 64-step BGM_GAME_BLITZ (~214 BPM): Energetic arcade fusion (Em7 -> Cmaj7 ->
 * D6 -> B7)
 */
static const u8 BGM_BLITZ_MEL[64] = {
    N(5, SEMI_E),  NOTE_REST,     N(5, SEMI_G),  N(5, SEMI_FS), N(5, SEMI_E),
    NOTE_REST,     N(4, SEMI_B),  N(5, SEMI_D),  N(5, SEMI_E),  N(5, SEMI_G),
    N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_A),  N(5, SEMI_G),  N(5, SEMI_FS),
    N(5, SEMI_D),  N(5, SEMI_C),  NOTE_REST,     N(5, SEMI_E),  N(5, SEMI_G),
    N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_A),  N(5, SEMI_G),  N(5, SEMI_E),
    NOTE_REST,     N(5, SEMI_C),  N(5, SEMI_D),  N(5, SEMI_E),  N(5, SEMI_G),
    N(5, SEMI_FS), N(5, SEMI_E),  N(5, SEMI_D),  NOTE_REST,     N(5, SEMI_FS),
    N(5, SEMI_A),  N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_A),  N(5, SEMI_FS),
    N(5, SEMI_D),  N(5, SEMI_FS), N(5, SEMI_A),  NOTE_REST,     N(6, SEMI_D),
    N(5, SEMI_B),  N(5, SEMI_A),  N(5, SEMI_FS), N(5, SEMI_DS), NOTE_REST,
    N(5, SEMI_FS), N(5, SEMI_A),  N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_A),
    N(5, SEMI_FS), N(5, SEMI_G),  N(5, SEMI_FS), N(5, SEMI_E),  N(5, SEMI_DS),
    N(4, SEMI_B),  N(5, SEMI_DS), N(5, SEMI_FS), NOTE_REST};

static const u8 BGM_BLITZ_PAD[64] = {
    N(3, SEMI_E), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_G),  NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, N(3, SEMI_C),  NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    N(3, SEMI_E), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_D),  NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, N(3, SEMI_FS), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    N(3, SEMI_B), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_DS), NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST};

static const u8 BGM_BLITZ_BAS[64] = {
    N(2, SEMI_E),  N(2, SEMI_E),  N(3, SEMI_E),  N(2, SEMI_E),  N(2, SEMI_E),
    N(3, SEMI_E),  N(2, SEMI_G),  N(2, SEMI_B),  N(2, SEMI_E),  N(2, SEMI_E),
    N(3, SEMI_E),  N(2, SEMI_E),  N(2, SEMI_D),  N(2, SEMI_E),  N(2, SEMI_G),
    N(2, SEMI_B),  N(2, SEMI_C),  N(2, SEMI_C),  N(3, SEMI_C),  N(2, SEMI_C),
    N(2, SEMI_C),  N(3, SEMI_C),  N(2, SEMI_E),  N(2, SEMI_G),  N(2, SEMI_C),
    N(2, SEMI_C),  N(3, SEMI_C),  N(2, SEMI_C),  N(2, SEMI_G),  N(2, SEMI_E),
    N(2, SEMI_D),  N(2, SEMI_C),  N(2, SEMI_D),  N(2, SEMI_D),  N(3, SEMI_D),
    N(2, SEMI_D),  N(2, SEMI_D),  N(3, SEMI_D),  N(2, SEMI_FS), N(2, SEMI_A),
    N(2, SEMI_D),  N(2, SEMI_D),  N(3, SEMI_D),  N(2, SEMI_D),  N(2, SEMI_A),
    N(2, SEMI_FS), N(2, SEMI_E),  N(2, SEMI_D),  N(2, SEMI_B),  N(2, SEMI_B),
    N(3, SEMI_B),  N(2, SEMI_B),  N(2, SEMI_B),  N(3, SEMI_B),  N(2, SEMI_DS),
    N(2, SEMI_FS), N(2, SEMI_B),  N(2, SEMI_A),  N(2, SEMI_G),  N(2, SEMI_FS),
    N(2, SEMI_E),  N(2, SEMI_DS), N(2, SEMI_CS), N(2, SEMI_B)};

static const u8 BGM_BLITZ_VIB[64] = {
    N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_E),  NOTE_REST,     N(5, SEMI_G),
    NOTE_REST,     N(5, SEMI_B),  NOTE_REST,     N(6, SEMI_E),  NOTE_REST,
    N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_G),  NOTE_REST,     N(5, SEMI_D),
    NOTE_REST,     N(5, SEMI_G),  NOTE_REST,     N(5, SEMI_C),  NOTE_REST,
    N(5, SEMI_E),  NOTE_REST,     N(5, SEMI_G),  NOTE_REST,     N(5, SEMI_B),
    NOTE_REST,     N(5, SEMI_G),  NOTE_REST,     N(5, SEMI_E),  NOTE_REST,
    N(5, SEMI_C),  NOTE_REST,     N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_D),
    NOTE_REST,     N(5, SEMI_FS), NOTE_REST,     N(5, SEMI_A),  NOTE_REST,
    N(5, SEMI_B),  NOTE_REST,     N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_FS),
    NOTE_REST,     N(5, SEMI_D),  NOTE_REST,     N(5, SEMI_FS), NOTE_REST,
    N(4, SEMI_B),  NOTE_REST,     N(5, SEMI_DS), NOTE_REST,     N(5, SEMI_FS),
    NOTE_REST,     N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_FS), NOTE_REST,
    N(5, SEMI_DS), NOTE_REST,     N(4, SEMI_B),  NOTE_REST};

/*
 * 64-step BGM_RIVAL_NYX (~165 BPM): Punk-goth A-minor groove (Am -> F -> G ->
 * Em)
 */
static const u8 BGM_NYX_MEL[64] = {
    N(4, SEMI_A), NOTE_REST,    N(5, SEMI_C), N(5, SEMI_E), N(5, SEMI_D),
    NOTE_REST,    N(5, SEMI_C), N(4, SEMI_B), N(4, SEMI_A), N(5, SEMI_C),
    N(5, SEMI_E), NOTE_REST,    N(5, SEMI_G), N(5, SEMI_E), N(5, SEMI_D),
    N(5, SEMI_C), N(4, SEMI_F), NOTE_REST,    N(4, SEMI_A), N(5, SEMI_C),
    N(5, SEMI_F), NOTE_REST,    N(5, SEMI_E), N(5, SEMI_C), N(4, SEMI_A),
    N(5, SEMI_C), N(5, SEMI_D), N(5, SEMI_C), N(4, SEMI_B), N(4, SEMI_A),
    N(4, SEMI_G), N(4, SEMI_F), N(4, SEMI_G), NOTE_REST,    N(4, SEMI_B),
    N(5, SEMI_D), N(5, SEMI_G), NOTE_REST,    N(5, SEMI_F), N(5, SEMI_D),
    N(4, SEMI_B), N(5, SEMI_D), N(5, SEMI_E), N(5, SEMI_D), N(5, SEMI_C),
    N(4, SEMI_B), N(4, SEMI_A), N(4, SEMI_G), N(4, SEMI_E), NOTE_REST,
    N(4, SEMI_G), N(4, SEMI_B), N(5, SEMI_E), NOTE_REST,    N(5, SEMI_D),
    N(4, SEMI_B), N(5, SEMI_C), N(4, SEMI_B), N(4, SEMI_A), N(4, SEMI_G),
    N(4, SEMI_E), N(4, SEMI_G), N(4, SEMI_B), NOTE_REST};

static const u8 BGM_NYX_PAD[64] = {
    N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(4, SEMI_C), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_F), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_A), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, N(3, SEMI_B), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    N(3, SEMI_E), NOTE_REST, NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_G), NOTE_REST, NOTE_REST,    NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,    NOTE_REST};

static const u8 BGM_NYX_BAS[64] = {
    N(2, SEMI_A), NOTE_REST,    N(2, SEMI_A), N(3, SEMI_A), N(2, SEMI_A),
    NOTE_REST,    N(2, SEMI_G), N(2, SEMI_A), N(2, SEMI_A), NOTE_REST,
    N(2, SEMI_A), N(3, SEMI_A), N(2, SEMI_E), N(2, SEMI_G), N(2, SEMI_A),
    N(2, SEMI_G), N(2, SEMI_F), NOTE_REST,    N(2, SEMI_F), N(3, SEMI_F),
    N(2, SEMI_F), NOTE_REST,    N(2, SEMI_E), N(2, SEMI_F), N(2, SEMI_F),
    NOTE_REST,    N(2, SEMI_F), N(3, SEMI_F), N(2, SEMI_C), N(2, SEMI_E),
    N(2, SEMI_F), N(2, SEMI_E), N(2, SEMI_G), NOTE_REST,    N(2, SEMI_G),
    N(3, SEMI_G), N(2, SEMI_G), NOTE_REST,    N(2, SEMI_F), N(2, SEMI_G),
    N(2, SEMI_G), NOTE_REST,    N(2, SEMI_G), N(3, SEMI_G), N(2, SEMI_D),
    N(2, SEMI_F), N(2, SEMI_G), N(2, SEMI_F), N(2, SEMI_E), NOTE_REST,
    N(2, SEMI_E), N(3, SEMI_E), N(2, SEMI_E), NOTE_REST,    N(2, SEMI_D),
    N(2, SEMI_E), N(2, SEMI_E), NOTE_REST,    N(2, SEMI_E), N(2, SEMI_G),
    N(2, SEMI_B), N(2, SEMI_A), N(2, SEMI_G), N(2, SEMI_E)};

static const u8 BGM_NYX_VIB[64] = {
    N(5, SEMI_E), NOTE_REST, N(5, SEMI_A), NOTE_REST, N(5, SEMI_C), NOTE_REST,
    N(5, SEMI_E), NOTE_REST, N(5, SEMI_A), NOTE_REST, N(5, SEMI_E), NOTE_REST,
    N(5, SEMI_C), NOTE_REST, N(4, SEMI_A), NOTE_REST, N(5, SEMI_C), NOTE_REST,
    N(5, SEMI_F), NOTE_REST, N(5, SEMI_A), NOTE_REST, N(5, SEMI_C), NOTE_REST,
    N(5, SEMI_F), NOTE_REST, N(5, SEMI_C), NOTE_REST, N(4, SEMI_A), NOTE_REST,
    N(4, SEMI_F), NOTE_REST, N(5, SEMI_D), NOTE_REST, N(5, SEMI_G), NOTE_REST,
    N(5, SEMI_B), NOTE_REST, N(5, SEMI_D), NOTE_REST, N(5, SEMI_G), NOTE_REST,
    N(5, SEMI_D), NOTE_REST, N(4, SEMI_B), NOTE_REST, N(4, SEMI_G), NOTE_REST,
    N(4, SEMI_B), NOTE_REST, N(5, SEMI_E), NOTE_REST, N(5, SEMI_G), NOTE_REST,
    N(5, SEMI_B), NOTE_REST, N(5, SEMI_E), NOTE_REST, N(4, SEMI_B), NOTE_REST,
    N(4, SEMI_G), NOTE_REST, N(4, SEMI_E), NOTE_REST};

/*
 * 64-step BGM_RIVAL_BOSS (~188 BPM): Don Ham boss theme (Dm -> Bb -> Gm -> A7)
 */
static const u8 BGM_BOSS_MEL[64] = {
    N(5, SEMI_D),  NOTE_REST,     N(5, SEMI_F), N(5, SEMI_A),  N(6, SEMI_D),
    NOTE_REST,     N(5, SEMI_A),  N(5, SEMI_F), N(5, SEMI_G),  N(5, SEMI_A),
    N(5, SEMI_AS), NOTE_REST,     N(5, SEMI_A), N(5, SEMI_G),  N(5, SEMI_F),
    N(5, SEMI_E),  N(4, SEMI_AS), NOTE_REST,    N(5, SEMI_D),  N(5, SEMI_F),
    N(5, SEMI_AS), NOTE_REST,     N(5, SEMI_A), N(5, SEMI_F),  N(5, SEMI_G),
    N(5, SEMI_F),  N(5, SEMI_D),  N(5, SEMI_C), N(4, SEMI_AS), N(5, SEMI_C),
    N(5, SEMI_D),  NOTE_REST,     N(4, SEMI_G), NOTE_REST,     N(4, SEMI_AS),
    N(5, SEMI_D),  N(5, SEMI_G),  NOTE_REST,    N(5, SEMI_F),  N(5, SEMI_D),
    N(5, SEMI_E),  N(5, SEMI_D),  N(5, SEMI_C), N(4, SEMI_AS), N(4, SEMI_A),
    N(4, SEMI_G),  N(4, SEMI_F),  N(4, SEMI_G), N(4, SEMI_A),  NOTE_REST,
    N(5, SEMI_CS), N(5, SEMI_E),  N(5, SEMI_A), NOTE_REST,     N(5, SEMI_G),
    N(5, SEMI_E),  N(5, SEMI_F),  N(5, SEMI_E), N(5, SEMI_D),  N(5, SEMI_CS),
    N(4, SEMI_A),  N(5, SEMI_CS), N(5, SEMI_E), NOTE_REST};

static const u8 BGM_BOSS_PAD[64] = {
    N(3, SEMI_D), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_F),  NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, N(3, SEMI_AS), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    N(4, SEMI_D), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_G),  NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, N(3, SEMI_AS), NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    N(3, SEMI_A), NOTE_REST, NOTE_REST,     NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, N(3, SEMI_CS), NOTE_REST, NOTE_REST,     NOTE_REST,
    NOTE_REST,    NOTE_REST, NOTE_REST,     NOTE_REST};

static const u8 BGM_BOSS_BAS[64] = {
    N(2, SEMI_D),  N(2, SEMI_D),  N(3, SEMI_D),  N(2, SEMI_D),  N(2, SEMI_D),
    N(3, SEMI_D),  N(2, SEMI_F),  N(2, SEMI_A),  N(2, SEMI_D),  N(2, SEMI_D),
    N(3, SEMI_D),  N(2, SEMI_D),  N(2, SEMI_C),  N(2, SEMI_D),  N(2, SEMI_F),
    N(2, SEMI_A),  N(2, SEMI_AS), N(2, SEMI_AS), N(3, SEMI_AS), N(2, SEMI_AS),
    N(2, SEMI_AS), N(3, SEMI_AS), N(2, SEMI_F),  N(2, SEMI_A),  N(2, SEMI_AS),
    N(2, SEMI_AS), N(3, SEMI_AS), N(2, SEMI_AS), N(2, SEMI_A),  N(2, SEMI_G),
    N(2, SEMI_F),  N(2, SEMI_D),  N(2, SEMI_G),  N(2, SEMI_G),  N(3, SEMI_G),
    N(2, SEMI_G),  N(2, SEMI_G),  N(3, SEMI_G),  N(2, SEMI_AS), N(3, SEMI_D),
    N(2, SEMI_G),  N(2, SEMI_G),  N(3, SEMI_G),  N(2, SEMI_G),  N(2, SEMI_F),
    N(2, SEMI_D),  N(2, SEMI_C),  N(2, SEMI_AS), N(2, SEMI_A),  N(2, SEMI_A),
    N(3, SEMI_A),  N(2, SEMI_A),  N(2, SEMI_A),  N(3, SEMI_A),  N(2, SEMI_CS),
    N(2, SEMI_E),  N(2, SEMI_A),  N(2, SEMI_G),  N(2, SEMI_F),  N(2, SEMI_E),
    N(2, SEMI_D),  N(2, SEMI_CS), N(2, SEMI_B),  N(2, SEMI_A)};

static const u8 BGM_BOSS_VIB[64] = {
    N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_D),  NOTE_REST,     N(5, SEMI_F),
    NOTE_REST,     N(5, SEMI_A),  NOTE_REST,     N(6, SEMI_D),  NOTE_REST,
    N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_F),  NOTE_REST,     N(5, SEMI_D),
    NOTE_REST,     N(5, SEMI_F),  NOTE_REST,     N(4, SEMI_AS), NOTE_REST,
    N(5, SEMI_D),  NOTE_REST,     N(5, SEMI_F),  NOTE_REST,     N(5, SEMI_AS),
    NOTE_REST,     N(5, SEMI_F),  NOTE_REST,     N(5, SEMI_D),  NOTE_REST,
    N(4, SEMI_AS), NOTE_REST,     N(5, SEMI_D),  NOTE_REST,     N(4, SEMI_G),
    NOTE_REST,     N(4, SEMI_AS), NOTE_REST,     N(5, SEMI_D),  NOTE_REST,
    N(5, SEMI_G),  NOTE_REST,     N(5, SEMI_D),  NOTE_REST,     N(4, SEMI_AS),
    NOTE_REST,     N(4, SEMI_G),  NOTE_REST,     N(5, SEMI_E),  NOTE_REST,
    N(4, SEMI_A),  NOTE_REST,     N(5, SEMI_CS), NOTE_REST,     N(5, SEMI_E),
    NOTE_REST,     N(5, SEMI_A),  NOTE_REST,     N(5, SEMI_E),  NOTE_REST,
    N(5, SEMI_CS), NOTE_REST,     N(4, SEMI_A),  NOTE_REST};

/*
 * 32-step BGM_HURRY: Syncopated minor endgame tension (Am -> F -> Dm -> E7)
 */
static const u8 BGM_HURRY_MEL[32] = {
    N(4, SEMI_A), N(5, SEMI_C), N(5, SEMI_E), NOTE_REST,    N(5, SEMI_D),
    N(5, SEMI_C), N(4, SEMI_B), N(4, SEMI_A), N(4, SEMI_F), N(4, SEMI_A),
    N(5, SEMI_C), NOTE_REST,    N(4, SEMI_B), N(4, SEMI_A), N(4, SEMI_G),
    N(4, SEMI_F), N(4, SEMI_D), N(4, SEMI_F), N(4, SEMI_A), NOTE_REST,
    N(5, SEMI_D), N(5, SEMI_C), N(4, SEMI_B), N(4, SEMI_A), N(4, SEMI_GS),
    N(4, SEMI_B), N(5, SEMI_E), NOTE_REST,    N(5, SEMI_D), N(5, SEMI_C),
    N(4, SEMI_B), NOTE_REST};

static const u8 BGM_HURRY_BAS[32] = {
    N(2, SEMI_A), NOTE_REST,    N(3, SEMI_A), NOTE_REST,    N(2, SEMI_A),
    N(2, SEMI_A), N(3, SEMI_A), NOTE_REST,    N(2, SEMI_F), NOTE_REST,
    N(3, SEMI_F), NOTE_REST,    N(2, SEMI_F), N(2, SEMI_F), N(3, SEMI_F),
    NOTE_REST,    N(2, SEMI_D), NOTE_REST,    N(3, SEMI_D), NOTE_REST,
    N(2, SEMI_D), N(2, SEMI_D), N(3, SEMI_D), NOTE_REST,    N(2, SEMI_E),
    NOTE_REST,    N(3, SEMI_E), NOTE_REST,    N(2, SEMI_E), N(2, SEMI_GS),
    N(2, SEMI_B), NOTE_REST};

static const u8 BGM_HURRY_VIB[32] = {
    N(5, SEMI_A), NOTE_REST,    NOTE_REST,    N(5, SEMI_E), NOTE_REST,
    N(5, SEMI_A), NOTE_REST,    N(5, SEMI_E), N(5, SEMI_F), NOTE_REST,
    NOTE_REST,    N(5, SEMI_C), NOTE_REST,    N(5, SEMI_F), NOTE_REST,
    N(5, SEMI_C), N(5, SEMI_D), NOTE_REST,    NOTE_REST,    N(4, SEMI_A),
    NOTE_REST,    N(5, SEMI_D), NOTE_REST,    N(4, SEMI_A), N(5, SEMI_E),
    NOTE_REST,    NOTE_REST,    N(4, SEMI_B), NOTE_REST,    N(5, SEMI_E),
    NOTE_REST,    N(5, SEMI_GS)};

/* Pentatonic scale notes for combo-pitching stone flips */
static const u8 FLIP_SCALE[8] = {N(4, SEMI_C), N(4, SEMI_D), N(4, SEMI_E),
                                 N(4, SEMI_G), N(4, SEMI_A), N(5, SEMI_C),
                                 N(5, SEMI_D), N(5, SEMI_E)};

static bool audio_enabled = TRUE;
static BgmTrack current_bgm = BGM_NONE;
static u16 bgm_tick = 0;
static u8 bgm_step = 0;
static bool bgm_step_ready = TRUE;

static SoundEffect sfx_active = SFX_CURSOR;
static bool sfx_pending = FALSE;
static u8 sfx_timer = 0;
static u8 sfx_param = 0;

static u8 psg_ch0_timer = 0;
static u8 psg_ch3_timer = 0;
static u8 fm_sfx_patch_id = 0xFF;
static u8 fm_perc_patch_id = 0xFF;

static u8 z80_acquire(void) { return Z80_getAndRequestBus(TRUE); }

static void z80_release(u8 was_taken) {
  if (!was_taken) {
    Z80_releaseBus();
  }
}

static void load_fm_patch(u8 part, u8 ch, const FmPatch *p) {
  u8 op;
  YM2612_writeReg(part, 0xB0 + ch, (p->fb << 3) | p->alg);
  YM2612_writeReg(part, 0xB4 + ch, p->pan);
  for (op = 0; op < 4; op++) {
    u8 slot = ch + SL_OFF[op];
    YM2612_writeReg(part, 0x30 + slot, (p->dt[op] << 4) | p->mul[op]);
    YM2612_writeReg(part, 0x40 + slot, p->tl[op]);
    YM2612_writeReg(part, 0x50 + slot, (p->rs[op] << 6) | p->ar[op]);
    YM2612_writeReg(part, 0x60 + slot, p->dr[op]);
    YM2612_writeReg(part, 0x70 + slot, p->sr[op]);
    YM2612_writeReg(part, 0x80 + slot, (p->sl[op] << 4) | p->rr[op]);
    YM2612_writeReg(part, 0x90 + slot, 0x00);
  }
}

static void fm_note_off(u8 part, u8 ch) {
  u8 global_ch = (part ? 4 : 0) + ch;
  YM2612_writeReg(0, 0x28, global_ch);
}

static void fm_note_on(u8 part, u8 ch, u8 note) {
  u8 oct = note / 12;
  u8 semi = note % 12;
  u16 fnum = FM_FNUM[semi];
  u8 global_ch = (part ? 4 : 0) + ch;

  if (oct > 7)
    oct = 7;

  YM2612_writeReg(0, 0x28, global_ch);
  YM2612_writeReg(part, 0xA4 + ch, (oct << 3) | (fnum >> 8));
  YM2612_writeReg(part, 0xA0 + ch, fnum & 0xFF);
  YM2612_writeReg(0, 0x28, 0xF0 | global_ch);
}

static void psg_play_ch0(u16 freq_hz, u8 env_vol, u8 frames) {
  PSG_setFrequency(0, freq_hz);
  PSG_setEnvelope(0, env_vol & 0x0F);
  psg_ch0_timer = frames;
}

static void psg_play_noise(u8 env_vol, u8 frames) {
  PSG_setNoise(PSG_NOISE_TYPE_WHITE, PSG_NOISE_FREQ_CLOCK2);
  PSG_setEnvelope(3, env_vol & 0x0F);
  psg_ch3_timer = frames;
}

static void silence_all_hw(void) {
  u8 bus = z80_acquire();
  u8 ch;
  for (ch = 0; ch < 3; ch++) {
    fm_note_off(0, ch);
    fm_note_off(1, ch);
  }
  z80_release(bus);

  PSG_setEnvelope(0, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(1, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(2, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(3, PSG_ENVELOPE_MIN);
  psg_ch0_timer = 0;
  psg_ch3_timer = 0;
}

void audio_init(void) {
  u8 bus = z80_acquire();
  YM2612_reset();
  load_fm_patch(0, 0, &PATCH_RHODES);
  load_fm_patch(0, 1, &PATCH_PAD);
  load_fm_patch(0, 2, &PATCH_BASS);
  load_fm_patch(1, 0, &PATCH_VIBES);
  load_fm_patch(1, 1, &PATCH_WOOD_CLACK);
  load_fm_patch(1, 2, &PATCH_KICK);
  z80_release(bus);

  fm_sfx_patch_id = 0;
  fm_perc_patch_id = 0;

  PSG_reset();
  PSG_setEnvelope(0, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(1, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(2, PSG_ENVELOPE_MIN);
  PSG_setEnvelope(3, PSG_ENVELOPE_MIN);

  bgm_tick = 0;
  bgm_step = 0;
  bgm_step_ready = TRUE;
  sfx_timer = 0;
  sfx_pending = FALSE;
}

void audio_set_enabled(bool enabled) {
  audio_enabled = enabled;
  if (!enabled) {
    silence_all_hw();
    sfx_timer = 0;
    sfx_pending = FALSE;
  }
}

void audio_set_bgm(BgmTrack track) {
  u8 bus;
  if (current_bgm == track)
    return;
  current_bgm = track;
  bgm_tick = 0;
  bgm_step = 0;
  bgm_step_ready = TRUE;
  bus = z80_acquire();
  fm_note_off(0, 0);
  fm_note_off(0, 1);
  fm_note_off(0, 2);
  fm_note_off(1, 0);
  fm_note_off(1, 2);
  z80_release(bus);
}

BgmTrack audio_get_bgm(void) { return current_bgm; }

BgmTrack audio_game_bgm_track(u8 bgmIndex) {
  switch (bgmIndex) {
  case 0:
    return BGM_GAME_ZEN;
  case 1:
    return BGM_GAME_BOSSA;
  case 2:
    return BGM_GAME_SWING;
  case 3:
    return BGM_GAME_BLITZ;
  case 5:
    return BGM_RIVAL_NYX;
  default:
    return BGM_NONE;
  }
}

BgmTrack audio_rival_bgm_track(u8 aiLevel) {
  switch (aiLevel) {
  case 1:
    return BGM_RIVAL_NYX;
  case 2:
    return BGM_GAME_BOSSA;
  case 3:
    return BGM_GAME_ZEN;
  case 4:
    return BGM_GAME_SWING;
  default:
    return BGM_RIVAL_BOSS;
  }
}

BgmTrack audio_resolve_game_bgm(u8 bgmIndex, u8 aiLevel) {
  if (bgmIndex == 5)
    return audio_rival_bgm_track(aiLevel);
  return audio_game_bgm_track(bgmIndex);
}

const char *audio_game_bgm_name(u8 bgmIndex) {
  switch (bgmIndex) {
  case 0:
    return "ZEN   94 ";
  case 1:
    return "BOSSA 115";
  case 2:
    return "SWING 150";
  case 3:
    return "BLITZ 214";
  case 5:
    return "RIVAL    ";
  default:
    return "OFF      ";
  }
}

void audio_play_sfx(SoundEffect sfx, u8 param) {
  if (!audio_enabled)
    return;
  sfx_active = sfx;
  sfx_param = param;
  sfx_pending = TRUE;
  sfx_timer = 0;
}

static void trigger_fm_sfx(u8 patch_id, const FmPatch *patch, u8 note) {
  if (fm_sfx_patch_id != patch_id) {
    load_fm_patch(1, 1, patch);
    fm_sfx_patch_id = patch_id;
  }
  fm_note_on(1, 1, note);
}

static void trigger_fm_perc(u8 patch_id, const FmPatch *patch, u8 note) {
  if (fm_perc_patch_id != patch_id) {
    load_fm_patch(1, 2, patch);
    fm_perc_patch_id = patch_id;
  }
  fm_note_on(1, 2, note);
}

static void step_bgm_locked(void) {
  u8 mel = NOTE_REST, pad = NOTE_REST, bas = NOTE_REST, vib = NOTE_REST;
  u8 step = bgm_step;
  u8 mod8 = step & 7;
  u8 mod16 = step & 15;

  if (current_bgm == BGM_TITLE) {
    mel = BGM_TITLE_MEL[step];
    pad = BGM_TITLE_PAD[step];
    bas = BGM_TITLE_BAS[step];
    vib = BGM_TITLE_VIB[step];
    if (mod8 == 0) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_C));
    } else if (mod8 == 4) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_C));
    }
    if ((step & 3) == 2 && psg_ch3_timer == 0) {
      psg_play_noise(12, 2);
    }
  } else if (current_bgm == BGM_GAME_ZEN) {
    mel = BGM_ZEN_MEL[step];
    pad = BGM_ZEN_PAD[step];
    bas = BGM_ZEN_BAS[step];
    vib = BGM_ZEN_VIB[step];
    if (mod16 == 0) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_D));
    } else if (mod16 == 8) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_D));
    }
    if ((step & 7) == 4 && psg_ch3_timer == 0) {
      psg_play_noise(14, 2);
    }
  } else if (current_bgm == BGM_GAME_BOSSA) {
    mel = BGM_BOSSA_MEL[step];
    pad = BGM_BOSSA_PAD[step];
    bas = BGM_BOSSA_BAS[step];
    vib = BGM_BOSSA_VIB[step];
    if (mod16 == 0 || mod16 == 6 || mod16 == 10) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_C));
    } else if (mod16 == 4 || mod16 == 12) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_D));
    }
    if ((step & 3) == 2 && psg_ch3_timer == 0) {
      psg_play_noise(13, 2);
    }
  } else if (current_bgm == BGM_GAME_SWING) {
    mel = BGM_SWING_MEL[step];
    pad = BGM_SWING_PAD[step];
    bas = BGM_SWING_BAS[step];
    vib = BGM_SWING_VIB[step];
    if (mod8 == 0 || mod8 == 5) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_C));
    } else if (mod8 == 2 || mod8 == 6) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_E));
    }
    if ((step & 1) == 1 && psg_ch3_timer == 0) {
      psg_play_noise(12, 2);
    }
  } else if (current_bgm == BGM_GAME_BLITZ) {
    mel = BGM_BLITZ_MEL[step];
    pad = BGM_BLITZ_PAD[step];
    bas = BGM_BLITZ_BAS[step];
    vib = BGM_BLITZ_VIB[step];
    if ((step & 3) == 0) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_E));
    } else if ((step & 3) == 2) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_E));
    }
    if ((step & 1) == 1 && psg_ch3_timer == 0) {
      psg_play_noise(12, 2);
    }
  } else if (current_bgm == BGM_RIVAL_NYX) {
    mel = BGM_NYX_MEL[step];
    pad = BGM_NYX_PAD[step];
    bas = BGM_NYX_BAS[step];
    vib = BGM_NYX_VIB[step];
    if (mod8 == 0 || mod8 == 3) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_A));
    } else if (mod8 == 2 || mod8 == 6) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_E));
    }
    if ((step & 1) == 1 && psg_ch3_timer == 0) {
      psg_play_noise(12, 2);
    }
  } else if (current_bgm == BGM_RIVAL_BOSS) {
    mel = BGM_BOSS_MEL[step];
    pad = BGM_BOSS_PAD[step];
    bas = BGM_BOSS_BAS[step];
    vib = BGM_BOSS_VIB[step];
    if ((step & 3) == 0) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_D));
    } else if ((step & 3) == 2) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_D));
    }
    if ((step & 1) == 1 && psg_ch3_timer == 0) {
      psg_play_noise(11, 2);
    }
  } else {
    mel = BGM_HURRY_MEL[step];
    bas = BGM_HURRY_BAS[step];
    vib = BGM_HURRY_VIB[step];
    if ((step & 3) == 0) {
      trigger_fm_perc(0, &PATCH_KICK, N(2, SEMI_D));
    } else if ((step & 3) == 2) {
      trigger_fm_perc(1, &PATCH_RIMSHOT, N(4, SEMI_E));
    }
    if (psg_ch3_timer == 0) {
      psg_play_noise(11, 2);
    }
  }

  if (mel != NOTE_REST)
    fm_note_on(0, 0, mel);
  if (pad != NOTE_REST)
    fm_note_on(0, 1, pad);
  if (bas != NOTE_REST)
    fm_note_on(0, 2, bas);
  if (vib != NOTE_REST)
    fm_note_on(1, 0, vib);
}

static void step_sfx_locked(void) {
  if (sfx_pending) {
    sfx_pending = FALSE;
    switch (sfx_active) {
    case SFX_CURSOR:
      psg_play_ch0(880 + (sfx_param & 3) * 40, 8, 3);
      break;
    case SFX_PLACE:
      trigger_fm_sfx(0, &PATCH_WOOD_CLACK, N(3, SEMI_D));
      psg_play_noise(5, 3);
      sfx_timer = 4;
      break;
    case SFX_FLIP: {
      u8 idx = (sfx_param < 8) ? sfx_param : 7;
      trigger_fm_sfx(1, &PATCH_MARIMBA, FLIP_SCALE[idx]);
      psg_play_ch0(523 + idx * 65, 7, 4);
      break;
    }
    case SFX_CORNER:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_C));
      psg_play_ch0(1046, 5, 5);
      sfx_timer = 14;
      break;
    case SFX_COACH:
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(5, SEMI_E));
      psg_play_ch0(659, 6, 4);
      sfx_timer = 10;
      break;
    case SFX_INVALID:
      trigger_fm_sfx(0, &PATCH_WOOD_CLACK, N(2, SEMI_C));
      psg_play_ch0(160, 5, 8);
      sfx_timer = 8;
      break;
    case SFX_PASS:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_G));
      psg_play_noise(7, 6);
      sfx_timer = 12;
      break;
    case SFX_UNDO:
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(4, SEMI_A));
      psg_play_ch0(440, 6, 5);
      sfx_timer = 8;
      break;
    case SFX_HURRY:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_E));
      psg_play_ch0(987, 5, 6);
      sfx_timer = 10;
      break;
    case SFX_WIN:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_C));
      psg_play_ch0(1046, 4, 8);
      sfx_timer = 36;
      break;
    case SFX_LOSE:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_G));
      psg_play_ch0(392, 5, 10);
      sfx_timer = 32;
      break;
    case SFX_MENU:
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(5, SEMI_G));
      psg_play_ch0(784, 6, 4);
      break;
    case SFX_SPLASH:
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_G));
      psg_play_ch0(784, 5, 5);
      sfx_timer = 24;
      break;
    }
    return;
  }

  if (sfx_timer == 0)
    return;
  sfx_timer--;

  switch (sfx_active) {
  case SFX_PLACE:
    if (sfx_timer == 2) {
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(4, SEMI_A));
    }
    break;
  case SFX_CORNER:
    if (sfx_timer == 9) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_E));
      psg_play_ch0(1318, 5, 5);
    } else if (sfx_timer == 4) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_G));
      psg_play_ch0(1568, 4, 8);
    }
    break;
  case SFX_COACH:
    if (sfx_timer == 5) {
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(5, SEMI_B));
      psg_play_ch0(987, 6, 6);
    }
    break;
  case SFX_INVALID:
    if (sfx_timer == 4) {
      psg_play_ch0(130, 6, 5);
    }
    break;
  case SFX_PASS:
    if (sfx_timer == 6) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_D));
    }
    break;
  case SFX_UNDO:
    if (sfx_timer == 4) {
      trigger_fm_sfx(1, &PATCH_MARIMBA, N(4, SEMI_E));
      psg_play_ch0(330, 7, 5);
    }
    break;
  case SFX_HURRY:
    if (sfx_timer == 5) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_A));
      psg_play_ch0(1318, 5, 6);
    }
    break;
  case SFX_WIN:
    if (sfx_timer == 28) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_E));
      psg_play_ch0(1318, 4, 8);
    } else if (sfx_timer == 20) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_G));
      psg_play_ch0(1568, 4, 8);
    } else if (sfx_timer == 10) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(6, SEMI_C));
      psg_play_ch0(2093, 3, 14);
    }
    break;
  case SFX_LOSE:
    if (sfx_timer == 24) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_F));
      psg_play_ch0(349, 5, 8);
    } else if (sfx_timer == 16) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_DS));
      psg_play_ch0(311, 5, 8);
    } else if (sfx_timer == 8) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(4, SEMI_C));
      psg_play_ch0(261, 5, 14);
    }
    break;
  case SFX_SPLASH:
    if (sfx_timer == 18) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(5, SEMI_B));
      psg_play_ch0(987, 5, 5);
    } else if (sfx_timer == 12) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(6, SEMI_D));
      psg_play_ch0(1175, 4, 6);
    } else if (sfx_timer == 6) {
      trigger_fm_sfx(2, &PATCH_CHIME_BRASS, N(6, SEMI_G));
      psg_play_ch0(1568, 3, 12);
    }
    break;
  default:
    break;
  }
}

void audio_update(void) {
  u8 bus;
  u16 step_len;
  u8 loop_len;

  if (!audio_enabled)
    return;

  if (psg_ch0_timer > 0) {
    psg_ch0_timer--;
    if (psg_ch0_timer == 0) {
      PSG_setEnvelope(0, PSG_ENVELOPE_MIN);
    }
  }
  if (psg_ch3_timer > 0) {
    psg_ch3_timer--;
    if (psg_ch3_timer == 0) {
      PSG_setEnvelope(3, PSG_ENVELOPE_MIN);
    }
  }

  bus = z80_acquire();

  if (current_bgm != BGM_NONE) {
    u16 step_budget;
    u16 tick_inc = IS_PAL_SYSTEM ? 6 : 5;
    switch (current_bgm) {
    case BGM_TITLE:
      step_len = 11;
      loop_len = 64;
      break;
    case BGM_GAME_ZEN:
      step_len = 16;
      loop_len = 64;
      break;
    case BGM_GAME_BOSSA:
      step_len = 13;
      loop_len = 64;
      break;
    case BGM_GAME_SWING:
      step_len = 10;
      loop_len = 64;
      break;
    case BGM_GAME_BLITZ:
      step_len = 7;
      loop_len = 64;
      break;
    case BGM_RIVAL_NYX:
      step_len = 9;
      loop_len = 64;
      break;
    case BGM_RIVAL_BOSS:
      step_len = 8;
      loop_len = 64;
      break;
    default:
      step_len = 7;
      loop_len = 32;
      break;
    }
    if (bgm_step_ready) {
      step_bgm_locked();
      bgm_step_ready = FALSE;
    }
    step_budget = (u16)(step_len * 5);
    bgm_tick += tick_inc;
    if (bgm_tick >= step_budget) {
      bgm_tick -= step_budget;
      bgm_step = (u8)((bgm_step + 1) % loop_len);
      bgm_step_ready = TRUE;
    }
  }

  step_sfx_locked();

  z80_release(bus);
}
