#ifndef GUARD_AGB_EEPROM_H
#define GUARD_AGB_EEPROM_H

#include "global.h"

/* Nintendo's EEPROM save library (EEPROM_V124). */

u16 eeprom_select_type_kbits(u16 kbits);
void dma3_copy(const void *src, void *dst, u16 count);
u16 eeprom_read_block(u16 idx, u16 *dst);
u16 eeprom_write_block_wait(u16 idx, u16 *src);
u16 eeprom_write_block(u16 idx, u16 *src, u8 wait);
u16 eeprom_verify(u16 idx, u16 *data);
u16 eeprom_write_verify_retry(u16 idx, u16 *data);

#endif /* GUARD_AGB_EEPROM_H */
