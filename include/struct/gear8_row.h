#ifndef GUARD_STRUCT_GEAR8_ROW_H
#define GUARD_STRUCT_GEAR8_ROW_H

#include "global.h"

/* A row of gRowTable8 (8 bytes): the stat of the gear's bonus at +4. */
struct Gear8Row
{
    u8 ***names;
    u8 stat;
    u8 filler5[0x8 - 0x5];
};

#endif // GUARD_STRUCT_GEAR8_ROW_H
