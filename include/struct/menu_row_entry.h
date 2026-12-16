#ifndef GUARD_STRUCT_MENU_ROW_ENTRY_H
#define GUARD_STRUCT_MENU_ROW_ENTRY_H

#include "global.h"

/* A 20-byte gRowTable / gRowTableC entry: per language, its texts (name, description). */
struct MenuRowEntry
{
    u8 ***names;
    u16 amount4;
    u8 filler6[0xA - 0x6];
    u8 unkA; /* icon (gTileInfoTbl index) */
    u8 fillerB[0xE - 0xB];
    u8 indexE;
    u8 fillerF[0x11 - 0xF];
    u8 kind11; /* bit n: bro n */
    u8 filler12[0x14 - 0x12];
};

#endif // GUARD_STRUCT_MENU_ROW_ENTRY_H
