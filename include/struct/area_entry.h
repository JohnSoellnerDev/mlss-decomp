#ifndef GUARD_STRUCT_AREA_ENTRY_H
#define GUARD_STRUCT_AREA_ENTRY_H

#include "global.h"

/* gAreaEntryTable[map & 0x7FFF]: 24 bytes per map (as in field/map_loader.c). */
struct AreaEntry
{
    u8 area;
    u8 layout;
    u8 filler2[0x5 - 0x2];
    u8 unk5; /* the map's BG palette set, through gRomBlockTable */
    u8 filler6[0x18 - 0x6];
};

#endif // GUARD_STRUCT_AREA_ENTRY_H
