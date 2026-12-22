#ifndef GUARD_STRUCT_AREA_ENTRY_H
#define GUARD_STRUCT_AREA_ENTRY_H

#include "global.h"

/* AreaEntry.flags */
#define AREA_LAYER_ORDER 0x60 /* which of BG1-BG3 is in front, see set_map_bg_controls */

/* gAreaEntryTable[map & 0x7FFF]: what a map is made of, 24 bytes per map. The map code reads the current
 * map's from a copy in RAM (gAreaLayerCfg, gCurAreaEntry), which scripts can change
 * (map_state_set_field_by_index). */
struct AreaEntry
{
    u8 area;
    u8 layout;
    u8 flags;          /* bit 4: copied to the scene's flags (scene_obj.c) */
    u8 tileset;        /* the row of gLoadList with its three parts of tile graphics */
    u8 metatileSet;    /* the pair of metatile sets in gTblMapLayers */
    u8 palette;        /* the BG palette set, through gRomBlockTable */
    u8 collisionTiles; /* the 256 collision tiles in gRomPtrTableA0 */
    u8 tileAnims;      /* the list of tile animations in gAnimListTable */
    u8 spriteSet;      /* the list of sprites in gSpriteTable */
    u8 blendAnim;      /* the alpha-blend animation in gMapEntryTable */
    u8 changeSet;      /* the list of changes in gLayer3Table, 0: none */
    u8 lineScroll;     /* low 5 bits: the line scroll in gBgSlotTable */
    u16 layerMode;     /* how BG1 and BG2 follow the camera (map_obj_start) */
    u16 unkE;          /* the scene's dataD8 (table_083d8e28) */
    u16 recordSet;     /* the area's record set in gRecordPtrTable */
    u16 layerOffset;   /* where BG1 and BG2 start (map_obj_start) */
    u32 unk14 : 8;     /* the slot target of slot 0 when the scene starts */
    u32 filler15 : 8;
    u32 unk16 : 16;    /* the scene's dataDC (table_085213d0) */
};

#endif // GUARD_STRUCT_AREA_ENTRY_H
