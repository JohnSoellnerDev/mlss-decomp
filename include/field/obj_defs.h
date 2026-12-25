#ifndef GUARD_FIELD_OBJ_DEFS_H
#define GUARD_FIELD_OBJ_DEFS_H

#include "global.h"

struct FieldObj;
struct RoomZoneTable;

/* A list of the objects of a room, with the sprites and palettes they need (gRoomObjLists). The header has
 * how many there are (bits 0-5 sprites, 6-10 palettes, 11-15 objects) and the distances back to the three
 * tables. */
#define ROOM_OBJS_SPRITES(header)  ((header) - (((header)[3] << 8) | (header)[2]))
#define ROOM_OBJS_PALETTES(header) ((header) - (((header)[5] << 8) | (header)[4]))

/* A word of a definition, which need not be aligned */
#define DEF_WORD(bytes) (((bytes)[3] << 24) | ((bytes)[2] << 16) | ((bytes)[1] << 8) | (bytes)[0])

/* The offset in pixels of a place from its cell has 5 bits, the highest one is the sign: this is the value of
 * a negative one. */
#define NEGATIVE_OFFSET(bits) ((bits) | -0x20)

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

/* Bits of a byte: `count` of them from `first` on */
#define DEF_BITS(byte, first, count) (((byte) >> (first)) & ((1 << (count)) - 1))

/* enum FieldObjType */
#define OBJ_DEF_TYPE(def) DEF_BITS((def)->flags[2], 3, 3)

/* The definitions of a room; header: the one of its list */
#define ROOM_OBJS_DEFS(header) ((const struct ObjDef *)((header) - (((header)[7] << 8) | (header)[6])))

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
