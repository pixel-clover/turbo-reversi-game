#ifndef GENESIS_H
#define GENESIS_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
typedef uint8_t bool;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

extern bool testIsPal;
#define IS_PAL_SYSTEM (testIsPal)

#endif /* GENESIS_H */
