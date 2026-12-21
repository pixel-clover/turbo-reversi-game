#ifndef SRAM_H
#define SRAM_H

#include "genesis.h"

void SRAM_enable(void);
void SRAM_enableRO(void);
void SRAM_disable(void);
u8 SRAM_readByte(u32 offset);
void SRAM_writeByte(u32 offset, u8 val);
void test_sram_reset(void);

#endif /* SRAM_H */
