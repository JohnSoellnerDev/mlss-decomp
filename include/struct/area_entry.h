#ifndef GUARD_STRUCT_AREA_ENTRY_H
#define GUARD_STRUCT_AREA_ENTRY_H

#include "global.h"

/* AreaEntry.flags: the order of the map's layers, front to back */
#define AREA_LAYER_ORDER       0x60
#define AREA_ORDER_BG1_BG2_BG3 0x00
#define AREA_ORDER_BG1_BG3_BG2 0x20
#define AREA_ORDER_BG3_BG1_BG2 0x40

/* AreaEntry.layerMode: how the layers behind or in front of the main one move */
#define AREA_BG2_DIR   0x0007 /* a drifting layer: its direction (gDriftX, gDriftY) */
#define AREA_BG2_DIR_X 0x0001 /* another speed than the camera's only sideways */
#define AREA_BG2_DIR_Y 0x0002 /* … only up and down */

#define AREA_BG1_DIR   0x0038
#define AREA_BG1_DIR_X 0x0008
#define AREA_BG1_DIR_Y 0x0010

#define AREA_BG2_SPEED         0x00C0 /* against the camera, a drifting layer: its own speed */
#define AREA_BG2_SPEED_FULL    0x0000
#define AREA_BG2_SPEED_QUARTER 0x0040
#define AREA_BG2_SPEED_HALF    0x0080
#define AREA_BG2_SPEED_DOUBLE  0x00C0

#define AREA_BG1_SPEED         0x0300
#define AREA_BG1_SPEED_FULL    0x0000
#define AREA_BG1_SPEED_QUARTER 0x0100
#define AREA_BG1_SPEED_HALF    0x0200
#define AREA_BG1_SPEED_DOUBLE  0x0300

#define AREA_BG2_WRAPS   0x0400
#define AREA_BG1_WRAPS   0x0800
#define AREA_BG2_MODE    0x3000
#define AREA_BG2_DRIFTS  0x1000
#define AREA_BG2_MOVABLE 0x2000 /* scripts can move it (field_map_move_layer) */

#define AREA_BG1_MODE    0xC000
#define AREA_BG1_DRIFTS  0x4000
#define AREA_BG1_MOVABLE 0x8000

/* AreaEntry.layerOffset: where the layers start, in pairs of screens with a sign */
#define AREA_BG2_Y          0x0007
#define AREA_BG2_Y_NEGATIVE 0x0008
#define AREA_BG2_X          0x0070
#define AREA_BG2_X_NEGATIVE 0x0080
#define AREA_BG1_Y          0x0700
#define AREA_BG1_Y_NEGATIVE 0x0800
#define AREA_BG1_X          0x7000
#define AREA_BG1_X_NEGATIVE 0x8000

/* gAreaEntryTable[map & 0x7FFF]: what a map is made of, 24 bytes per map. The map code reads the current
 * map's from a copy in RAM (gAreaLayerCfg, gCurAreaEntry), which scripts can change
 * (area_set_field). */
struct AreaEntry
{
    u8 area;
    u8 layout;
    u8 flags;          /* bit 4: copied to the scene's flags (field/room.c) */
    u8 tileset;        /* the row of gMapTilesetParts with its three parts of tile graphics */
    u8 metatileSet;    /* the pair of metatile sets in gMapMetatilePairs */
    u8 palette;        /* the BG palette set, through gMapPaletteNumbers */
    u8 collisionTiles; /* the 256 collision tiles in gMapGridTiles */

    u8 tileAnims;    /* the list of tile animations in gMapTileAnims */
    u8 paletteAnims; /* the list of palette animations in gMapPaletteAnims */
    u8 blendAnim;    /* the alpha-blend animation in gMapBlendAnims */
    u8 changeSet;    /* the list of changes in gMapChanges, 0: none */
    u8 lineScroll;   /* low 5 bits: the line scroll in gMapWaves */

    u16 layerMode;   /* how BG1 and BG2 follow the camera (field_map_init) */
    u16 zones;       /* Room.zoneTable (get_room_zones) */
    u16 objList;     /* the area's record set in gRoomObjLists */
    u16 layerOffset; /* where BG1 and BG2 start (field_map_init) */

    u32 music    : 8; /* the song of the room */
    u32 filler15 : 8;
    u32 blocks   : 16; /* Room.blockTable (get_room_blocks) */
};

/* The pictures of maps, after the maps themselves (field_map_init, menu_map_init) */
#define MAP_OF_THE_WORLD   0x200
#define MAP_OF_THE_CREDITS 0x207 /* the first one */

extern struct AreaEntry gAreaLayerCfg;
extern const struct AreaEntry gAreaEntryTable[];
extern u8 *const gRoomObjLists[];

#endif /* GUARD_STRUCT_AREA_ENTRY_H */
