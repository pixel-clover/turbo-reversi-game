#include "genesis.h"

__attribute__((externally_visible)) const ROMHeader rom_header = {
#if (ENABLE_BANK_SWITCH != 0)
    "SEGA SSF        ",
#elif (MODULE_MEGAWIFI != 0)
    "SEGA MEGAWIFI   ",
#else
    "SEGA MEGA DRIVE ",
#endif
    "(C)TURBOREV 2026",
    "TURBO REVERSI                                   ",
    "TURBO REVERSI                                   ",
    "GM 00000002-00",
    0x000,
    "JD              ",
    0x00000000,
#if (ENABLE_BANK_SWITCH != 0)
    0x003FFFFF,
#else
    0x000FFFFF,
#endif
    0xE0FF0000,
    0xE0FFFFFF,
    "RA",
    0xF820,
    0x00200001,
    0x00203FFF,
    "            ",
    "TURBO REVERSI FOR SEGA GENESIS          ",
    "JUE             "};
