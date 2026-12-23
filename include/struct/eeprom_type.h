#ifndef GUARD_STRUCT_EEPROM_TYPE_H
#define GUARD_STRUCT_EEPROM_TYPE_H

#include "global.h"

/* An EEPROM size the save code can drive (gEepromType points at the one in use) */
struct EepromType
{
    u32 size;     /* +0x00 */
    u16 blocks;   /* +0x04 */
    u16 waitcnt;  /* +0x06 */
    u8 addrBits;  /* +0x08 */
};

extern const struct EepromType *gEepromType;

#endif /* GUARD_STRUCT_EEPROM_TYPE_H */
