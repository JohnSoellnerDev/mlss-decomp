#ifndef GUARD_STRUCT_AREA_ENTRY_H
#define GUARD_STRUCT_AREA_ENTRY_H

#include "global.h"

/* gAreaEntryTable[map & 0x7FFF]: 24 bytes per map (as in field/map_loader.c). */
struct AreaEntry
{
    u8 area;
    u8 layout;
    u8 flags2;      /* bit 4: copied to the scene's flags (scene_obj.c) */
    u8 filler3[0x5 - 0x3];
    u8 unk5;        /* the map's BG palette set, through gRomBlockTable */
    u8 filler6[0xE - 0x6];
    u16 unkE;       /* the scene's dataD8 (table_083d8e28) */
    u16 recordSet;  /* the area's record set in gRecordPtrTable */
    u8 filler12[0x14 - 0x12];
    u8 unk14;       /* the slot target of slot 0 when the scene starts */
    u8 filler15;
    u16 unk16;      /* the scene's dataDC (table_085213d0) */
};

#endif // GUARD_STRUCT_AREA_ENTRY_H
