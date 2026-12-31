#ifndef GUARD_FIELD_OBJ_DEFS_H
#define GUARD_FIELD_OBJ_DEFS_H

#include "global.h"

struct FieldObj;
struct RoomZoneTable;

/* The definition of an object. All in bytes, as it need not be aligned; several values share some of them. */
struct ObjDef
{
    /* 00 */ u8 cellX;
    /* 01 */ u8 cellY;
    /* 02 */ u8 cellZ;   /* bits 0-6: in half cells, 7: hasTileMap */
    /* 03 */ u8 offsetX; /* bits 0-4: from the cell, 5-7: the lower bits of the offset along z */
    /* 04 */ u8 offsetY; /* bits 0-4: from the cell, 5-6: the upper bits of the offset along z */

    /* 05 */ u8 spriteKind;  /* bits 0-6, NO_DEF_SPRITE_KIND */
    /* 06 */ u8 spriteExtra; /* bits 0-5, NO_DEF_SPRITE_EXTRA */
    /* 07 */ u8 defaultRecord;

    /* 08 */ u8 word0[4]; /* FieldObj.defWord0 */
    /* 0C */ u8 word1[4]; /* FieldObj.defWord1 */
    /* 10 */ u8 flags[3]; /* see obj_load_def */
    /* 13 */ u8 unk13;
};

#define NO_DEF_SPRITE_KIND  0x7F
#define NO_DEF_SPRITE_EXTRA 0x3F

struct FieldObj *obj_load_def(u16 objList, u8 index, struct FieldObj *obj);
void enemy_body_load_def(u8 index, struct FieldObj *source, struct FieldObj *obj);
bool enemy_find_body_def(u16 objList, u8 *index, struct FieldObj *obj);
u32 room_objs_type(u16 objList, u8 index);
u8 room_objs_count(u16 objList, u8 *count);
u8 *room_objs_palettes(u16 objList, u8 *count);
u8 *room_objs_sprites(u16 objList, u8 *count);
struct RoomZoneTable *get_room_zones(u16 index);
u8 *get_room_blocks(u16 index);

#endif /* GUARD_FIELD_OBJ_DEFS_H */
