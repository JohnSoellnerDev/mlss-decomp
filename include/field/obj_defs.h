#ifndef GUARD_FIELD_OBJ_DEFS_H
#define GUARD_FIELD_OBJ_DEFS_H

#include "global.h"

class FieldObj;
struct RoomZoneTable;

/* The definition of an object. All in bytes, as it need not be aligned; several values share some of them. */
struct ObjDef
{
    /* 00 */ u8 cellX;
    /* 01 */ u8 cellY;
    /* 02 */ u8 cellZ;   /* bits 0-6: in half cells, 7: DEF_HAS_TILE_MAP */
    /* 03 */ u8 offsetX; /* bits 0-4: from the cell, 5-7: the lower bits of the offset along z */
    /* 04 */ u8 offsetY; /* bits 0-4: from the cell, 5-6: the upper bits of the offset along z */

    /* 05 */ u8 spriteKind;  /* bits 0-6, NO_DEF_SPRITE_KIND */
    /* 06 */ u8 spriteExtra; /* bits 0-5, NO_DEF_SPRITE_EXTRA */
    /* 07 */ u8 defaultRecord;

    /* 08 */ u8 word0[4]; /* FieldObj.defWord0: the script it starts with */

    /* FieldObj.defWord1: the script for a bro who meets it. Of an enemy its battle and of a rock the hammer
     * that breaks it (bits 0-9), and from bit 10 on the flag that keeps it away */
    /* 0C */ u8 word1[4];
    /* 10 */ u8 flags[3]; /* enum ObjDefFlag */
    /* 13 */ u8 unk13;
};

#define DEF_HAS_TILE_MAP 0x80

#define NO_DEF_SPRITE_KIND  0x7F
#define NO_DEF_SPRITE_EXTRA 0x3F

/* ObjDef.flags, the first byte being the lowest one: the fields of FieldObj with these names */
enum ObjDefFlag
{
    DEF_ENABLED = 1 << 0, /* active and visible from the start */
    /* bits 1-3: enum ObjTrigger */
    DEF_TURNS_TO_BRO = 1 << 4,
    DEF_SOLID_TO_BROS = 1 << 5,
    DEF_STOPPED_BY_BROS = 1 << 6,
    DEF_TOUCHABLE = 1 << 7,

    DEF_STOPPED_BY_OBJS = 1 << 8,
    DEF_SOLID_TO_OBJS = 1 << 9,
    DEF_STOPPED_BY_TILES = 1 << 10,
    DEF_AUTO_PRIORITY = 1 << 11,
    DEF_AIRBORNE = 1 << 12,
    DEF_FOLLOWS_FLOOR = 1 << 13,
    DEF_ACTIVE_OFFSCREEN = 1 << 14,
    DEF_OWN_PALETTE_ANIM = 1 << 15,

    /* bits 16-18: SHADOW_*, 19-21: enum FieldObjType */
    DEF_STANDABLE = 1 << 22,
    DEF_ALLOWS_ACTIONS = 1 << 23
};

FieldObj *obj_load_def(u16 objList, u8 index, FieldObj *obj);
void enemy_body_load_def(u8 index, FieldObj *source, FieldObj *obj);
bool enemy_find_body_def(u16 objList, u8 *index, FieldObj *obj);
u32 room_objs_type(u16 objList, u8 index);
u8 room_objs_count(u16 objList, u8 *count);
void *room_objs_palettes(u16 objList, u8 *count);
void *room_objs_sprites(u16 objList, u8 *count);
RoomZoneTable *get_room_zones(u16 index);
u8 *get_room_blocks(u16 index);

/* The second body of an enemy, in pixels. All in bytes, as it need not be aligned; a zero sprite ends the
 * table. */
struct EnemyBodyDef
{
    /* 00 */ u8 sprite[2]; /* of the enemy that has it */
    /* 02 */ u8 boxWidth;
    /* 03 */ u8 boxHeight;
    /* 04 */ u8 boxDepth;
    /* 05 */ u8 tileBoxWidth;
    /* 06 */ u8 tileBoxHeight;
    /* 07 */ u8 tileBoxDepth;
    /* 08 */ u8 shadowKind; /* not used, see enemy_body_load_def */
} __attribute__((packed));

extern EnemyBodyDef gEnemyBodyDefs[];

extern RoomZoneTable *const gRoomZoneTables[];
extern u8 *const gRoomBlockTables[];

#endif /* GUARD_FIELD_OBJ_DEFS_H */
