#ifndef GUARD_STRUCT_SAVE_SLOT_H
#define GUARD_STRUCT_SAVE_SLOT_H

#include "global.h"

/* One save slot in the EEPROM image (gUnk_03000FFC + 0x10 + n * 0x6F8), see code_081233BC.c. */
struct SaveSlot
{
    u8 index;
    u8 sum;
    u8 tag[2];
    u8 data[1772];
    u32 playTime; /* gSys.playTime when saved */
    u8 tail[4];
};

#endif // GUARD_STRUCT_SAVE_SLOT_H
