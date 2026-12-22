#ifndef VERSION_H
#define VERSION_H

#define GAME_VERSION_MAJOR 0
#define GAME_VERSION_MINOR 2
#define GAME_VERSION_PATCH 0

#define GAME_VERSION_STR "0.2.0"
#define GAME_VERSION_TAG "V" GAME_VERSION_STR

/* 2-digit Sega Genesis ROM revision suffix ("00".."99"). */
#define GAME_ROM_REVISION "01"

/* Exact Genesis ROMHeader field strings (14 bytes and 40 bytes). */
#define GAME_ROM_SERIAL "GM 00000002-" GAME_ROM_REVISION
#define GAME_ROM_NOTES "TURBO REVERSI " GAME_VERSION_TAG " FOR SEGA GENESIS   "

#endif /* VERSION_H */
