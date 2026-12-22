#include "../version.h"
#include "genesis.h"

typedef char rom_serial_len_check[(sizeof(GAME_ROM_SERIAL) - 1 == 14) ? 1 : -1];
typedef char rom_notes_len_check[(sizeof(GAME_ROM_NOTES) - 1 == 40) ? 1 : -1];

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
    GAME_ROM_SERIAL,
    0x000,
    "J6M             ",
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
    GAME_ROM_NOTES,
    "JUE             "};
