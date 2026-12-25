/* The definitions of the objects, enemies, zones and blocks of a room, and making an object from one. */

#include "global.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "struct/area_entry.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"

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

extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

#define ENEMY_BODY_DEFS ((const struct EnemyBodyDef *)(gTeeheeValleyRodsAndOrbsAnim + 0x15E1E))

/* Sets up an object from entry `index` of a room's list. Each axis of its place is a tile and a signed 5-bit
 * offset in pixels. */
struct FieldObj *obj_load_def(u16 objList, u8 index, struct FieldObj *obj)
{
    const struct ObjDef *def;
    s32 offsetX;
    s32 offsetY;
    s32 offsetZ;
    s32 x;
    s32 y;
    s32 z;
    u32 enabled;
    u32 number;

    def = ROOM_OBJS_DEFS(*(gRoomObjLists + objList)) + index;
    offsetX = DEF_BITS(def->offsetX, 0, 5);
    x = PIXELS(CELL_PIXELS(def->cellX) + ((def->offsetX & 0x10) ? NEGATIVE_OFFSET(offsetX) : offsetX));
    offsetY = DEF_BITS(def->offsetY, 0, 5);
    y = PIXELS(CELL_PIXELS(def->cellY) + ((def->offsetY & 0x10) ? NEGATIVE_OFFSET(offsetY) : offsetY));
    offsetZ = ((def->offsetY >> 2) & 0x18) | (def->offsetX >> 5);
    z = PIXELS(DEF_BITS(def->cellZ, 0, 7) * 8 + ((def->offsetY & 0x40) ? NEGATIVE_OFFSET(offsetZ) : offsetZ));
    obj_place(obj, x, y, z, 1, 0);

    enabled = DEF_BITS(def->flags[0], 0, 1);
    obj->active = enabled;
    obj->visible = enabled;
    FIELD_OBJ_SET(obj, trigger, DEF_BITS(def->flags[0], 1, 3))
    FIELD_OBJ_SET(obj, turnsToBro, DEF_BITS(def->flags[0], 4, 1))
    FIELD_OBJ_SET(obj, solidToBros, DEF_BITS(def->flags[0], 5, 1))
    FIELD_OBJ_SET(obj, stoppedByBros, DEF_BITS(def->flags[0], 6, 1))
    obj->touchable = DEF_BITS(def->flags[0], 7, 1);

    FIELD_OBJ_SET(obj, stoppedByObjs, DEF_BITS(def->flags[1], 0, 1))
    FIELD_OBJ_SET(obj, solidToObjs, DEF_BITS(def->flags[1], 1, 1))
    FIELD_OBJ_SET(obj, stoppedByTiles, DEF_BITS(def->flags[1], 2, 1))
    FIELD_OBJ_SET(obj, autoPriority, DEF_BITS(def->flags[1], 3, 1))
    FIELD_OBJ_SET(obj, allowsActions, DEF_BITS(def->flags[2], 7, 1))
    FIELD_OBJ_SET(obj, airborne, DEF_BITS(def->flags[1], 4, 1))
    FIELD_OBJ_SET(obj, followsFloor, DEF_BITS(def->flags[1], 5, 1))
    FIELD_OBJ_SET(obj, activeOffscreen, DEF_BITS(def->flags[1], 6, 1))
    FIELD_OBJ_SET(obj, type, DEF_BITS(def->flags[2], 3, 3))
    FIELD_OBJ_SET(obj, ownPaletteAnim, DEF_BITS(def->flags[1], 7, 1))
    obj->standable = DEF_BITS(def->flags[2], 6, 1);

    number = DEF_BITS(def->spriteKind, 0, 7);
    obj->spriteKindIndex = (number == NO_DEF_SPRITE_KIND) ? NO_SPRITE_KIND : number;
    number = DEF_BITS(def->spriteExtra, 0, 6);
    obj->spriteExtraIndex = (number == NO_DEF_SPRITE_EXTRA) ? NO_SPRITE_EXTRA : number;
    FIELD_OBJ_SET(obj, hasTileMap, DEF_BITS(def->cellZ, 7, 1));
    obj->defaultRecord = def->defaultRecord;
    obj->defWord0 = DEF_WORD(def->word0);
    obj->defWord1.word = DEF_WORD(def->word1);

    if ((obj->shadowKind = DEF_BITS(def->flags[2], 0, 3)) == SHADOW_NONE)
    {
        obj->shadowKind = SHADOW_SMALL;
        obj->hasShadow = 0;
    }
    else
    {
        obj->hasShadow = 1;
    }

    obj->interacts = 1;
    return obj;
}

/* Sets up the second body of the enemy `source` from entry `index` of the body table; what is not there
 * comes from the enemy. */
void enemy_body_load_def(u8 index, struct FieldObj *source, struct FieldObj *obj)
{
    const struct EnemyBodyDef *def;

    def = ENEMY_BODY_DEFS + index;
    obj->active = 0;
    obj->visible = 0;

    obj->tileBoxWidth = PIXELS(def->tileBoxWidth);
    obj->tileBoxHeight = PIXELS(def->tileBoxHeight);
    obj->tileBoxDepth = PIXELS(def->tileBoxDepth);
    obj->boxWidth = PIXELS(def->boxWidth);
    obj->boxHeight = PIXELS(def->boxHeight);
    obj->boxDepth = PIXELS(def->boxDepth);

    FIELD_OBJ_SET(obj, trigger, source->trigger)
    obj->turnsToBro = source->turnsToBro;
    obj->solidToBros = source->solidToBros;
    obj->stoppedByBros = source->stoppedByBros;
    obj->touchable = source->touchable;
    FIELD_OBJ_SET(obj, stoppedByObjs, source->stoppedByObjs)
    obj->solidToObjs = source->solidToObjs;
    obj->stoppedByTiles = source->stoppedByTiles;
    obj->autoPriority = source->autoPriority;
    obj->allowsActions = source->allowsActions;
    obj->airborne = source->airborne;
    obj->followsFloor = source->followsFloor;
    obj->activeOffscreen = source->activeOffscreen;
    FIELD_OBJ_SET(obj, type, source->type)
    obj->ownPaletteAnim = source->ownPaletteAnim;

    obj->standable = source->standable;
    obj->spriteKindIndex = source->spriteKindIndex;
    obj->spriteExtraIndex = source->spriteExtraIndex;
    obj->hasTileMap = source->hasTileMap;
    obj->defaultRecord = source->defaultRecord;
    obj->defWord0 = source->defWord0;
    obj->defWord1.word = source->defWord1.word;

    /* sic: as in the definition of an object, but this one is shorter: it is a byte of a later entry */
    if ((obj->shadowKind = DEF_BITS(((const struct ObjDef *)def)->flags[2], 0, 3)) == SHADOW_NONE)
    {
        obj->shadowKind = SHADOW_SMALL;
        obj->hasShadow = 0;
    }
    else
    {
        obj->hasShadow = 1;
    }

    obj->interacts = source->interacts;
}

extern struct RoomZoneTable *const gRoomZoneTables[];
extern u8 *const gRoomBlockTables[];

/* Looks for a second body for the enemy's sprite. Returns 1 and its number in the body table when it has
 * one. */
bool enemy_find_body_def(u16 objList, u8 *index, struct FieldObj *obj)
{
    u16 *sprites;
    const struct EnemyBodyDef *def;
    u16 sprite;
    u16 bodySprite;

    sprites = (u16 *)ROOM_OBJS_SPRITES(*(gRoomObjLists + objList));
    def = ENEMY_BODY_DEFS;
    sprite = sprites[obj->spriteKindIndex];
    bodySprite = def->sprite[1] << 8 | def->sprite[0];
    for (*index = 0; bodySprite != 0; (*index)++)
    {
        if (bodySprite == sprite)
            return true;

        def++;
        bodySprite = def->sprite[1] << 8 | def->sprite[0];
    }

    return false;
}

/* The enum FieldObjType of entry `index` of a room's list; the first two are the bros. */
u32 room_objs_type(u16 objList, u8 index)
{
    const struct ObjDef *def;

    if (index <= 1)
        return FIELD_OBJ_BRO;

    def = ROOM_OBJS_DEFS(*(gRoomObjLists + objList)) + index;
    return OBJ_DEF_TYPE(def);
}

u8 room_objs_count(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = header[1] >> 3;
    return *count;
}

/* The palettes the objects of a list need, and how many. */
u8 *room_objs_palettes(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = ((header[1] << 2) | (header[0] >> 6)) & 0x1F;
    return ROOM_OBJS_PALETTES(header);
}

/* The sprites the objects of a list need, and how many. */
u8 *room_objs_sprites(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = header[0] & 0x3F;
    return ROOM_OBJS_SPRITES(header);
}

struct RoomZoneTable *get_room_zones(u16 index)
{
    return *(gRoomZoneTables + index);
}

u8 *get_room_blocks(u16 index)
{
    return *(gRoomBlockTables + index);
}
