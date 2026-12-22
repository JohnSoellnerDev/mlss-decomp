#ifndef GUARD_STRUCT_GEAR8_ROW_H
#define GUARD_STRUCT_GEAR8_ROW_H

#include "global.h"
#include "struct/gear_effect.h"

/* A row of gRowTable8 (8 bytes): an accessory. */
struct Gear8Row
{
    u8 ***names;
    u8 stat; /* enum GearEffect - 1 */
    u8 filler5[0x8 - 0x5];
};

#endif // GUARD_STRUCT_GEAR8_ROW_H
