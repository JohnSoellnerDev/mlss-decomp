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

extern const EnemyBodyDef gEnemyBodyDefs[];
extern RoomZoneTable *const gRoomZoneTables[];
extern u8 *const gRoomBlockTables[];

/* Sets up an object from entry `index` of a room's list. Each axis of its place is a tile and a signed 5-bit
 * offset in pixels. */
FieldObj *obj_load_def(u16 objList, u8 index, FieldObj *obj)
{
    /* the definitions come before the header of the list; the header says how far back */
    u8 *header = *(gRoomObjLists + objList);
    const ObjDef *def = (const ObjDef *)(header - ((header[7] << 8) | header[6])) + index;
    s32 offsetX = def->offsetX & 0x1F;
    s32 x = (def->cellX * 16 + ((def->offsetX & 0x10) ? offsetX | -0x20 : offsetX)) * ONE_PIXEL;
    s32 offsetY = def->offsetY & 0x1F;
    s32 y = (def->cellY * 16 + ((def->offsetY & 0x10) ? offsetY | -0x20 : offsetY)) * ONE_PIXEL;
    s32 offsetZ = ((def->offsetY >> 2) & 0x18) | (def->offsetX >> 5);
    s32 z = ((def->cellZ & 0x7F) * 8 + ((def->offsetY & 0x40) ? offsetZ | -0x20 : offsetZ)) * ONE_PIXEL;
    obj->place(x, y, z, 1, 0);

    /* bit 0 of the first flag byte: the object starts on and shown */
    u32 enabled = def->flags[0] & 1;
    obj->active = enabled;
    obj->visible = enabled;
    obj->trigger = (def->flags[0] >> 1) & 7;
    obj->turnsToBro = (def->flags[0] >> 4) & 1;
    obj->solidToBros = (def->flags[0] >> 5) & 1;
    obj->stoppedByBros = (def->flags[0] >> 6) & 1;

    /* what the bros and the other objects can do with it */
    obj->touchable = (def->flags[0] >> 7) & 1;
    obj->stoppedByObjs = def->flags[1] & 1;
    obj->solidToObjs = (def->flags[1] >> 1) & 1;
    obj->stoppedByTiles = (def->flags[1] >> 2) & 1;
    obj->autoPriority = (def->flags[1] >> 3) & 1;
    obj->allowsActions = (def->flags[2] >> 7) & 1;

    /* airborne and following the floor, and more: the rest of the second flag byte */
    obj->airborne = (def->flags[1] >> 4) & 1;
    obj->followsFloor = (def->flags[1] >> 5) & 1;
    obj->activeOffscreen = (def->flags[1] >> 6) & 1;
    obj->type = (def->flags[2] >> 3) & 7;
    obj->ownPaletteAnim = (def->flags[1] >> 7) & 1;
    obj->standable = (def->flags[2] >> 6) & 1;

    /* the sprite kinds; the value for none becomes NO_SPRITE_KIND */
    u32 number = def->spriteKind & 0x7F;
    obj->spriteKindIndex = (number == NO_DEF_SPRITE_KIND) ? NO_SPRITE_KIND : number;

    number = def->spriteExtra & 0x3F;
    obj->spriteExtraIndex = (number == NO_DEF_SPRITE_EXTRA) ? NO_SPRITE_EXTRA : number;
    obj->hasTileMap = (def->cellZ >> 7) & 1;
    obj->defaultRecord = def->defaultRecord;
    obj->defWord0 = (def->word0[3] << 24) | (def->word0[2] << 16) | (def->word0[1] << 8) | def->word0[0];
    obj->defWord1.word = (def->word1[3] << 24) | (def->word1[2] << 16) | (def->word1[1] << 8) | def->word1[0];

    /* without a shadow kind the object gets a small one that is not shown */
    if ((obj->shadowKind = def->flags[2] & 7) == SHADOW_NONE)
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
void enemy_body_load_def(u8 index, FieldObj *source, FieldObj *obj)
{
    const EnemyBodyDef *def = &gEnemyBodyDefs[index];

    /* the second body starts hidden; its sizes come from the body table, in pixels */
    obj->active = 0;
    obj->visible = 0;
    obj->tileBoxWidth = def->tileBoxWidth * ONE_PIXEL;
    obj->tileBoxHeight = def->tileBoxHeight * ONE_PIXEL;
    obj->tileBoxDepth = def->tileBoxDepth * ONE_PIXEL;
    obj->boxWidth = def->boxWidth * ONE_PIXEL;
    obj->boxHeight = def->boxHeight * ONE_PIXEL;
    obj->boxDepth = def->boxDepth * ONE_PIXEL;

    /* everything else is copied from the enemy it belongs to */
    obj->trigger = source->trigger;
    obj->turnsToBro = source->turnsToBro;
    obj->solidToBros = source->solidToBros;
    obj->stoppedByBros = source->stoppedByBros;
    obj->touchable = source->touchable;
    obj->stoppedByObjs = source->stoppedByObjs;

    obj->solidToObjs = source->solidToObjs;
    obj->stoppedByTiles = source->stoppedByTiles;
    obj->autoPriority = source->autoPriority;
    obj->allowsActions = source->allowsActions;
    obj->airborne = source->airborne;
    obj->followsFloor = source->followsFloor;
    obj->activeOffscreen = source->activeOffscreen;
    obj->type = source->type;

    obj->ownPaletteAnim = source->ownPaletteAnim;
    obj->standable = source->standable;
    obj->spriteKindIndex = source->spriteKindIndex;
    obj->spriteExtraIndex = source->spriteExtraIndex;
    obj->hasTileMap = source->hasTileMap;
    obj->defaultRecord = source->defaultRecord;
    obj->defWord0 = source->defWord0;
    obj->defWord1.word = source->defWord1.word;

    /* sic: as in the definition of an object, but this one is shorter: it is a byte of a later entry */
    if ((obj->shadowKind = ((const ObjDef *)def)->flags[2] & 7) == SHADOW_NONE)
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

u8 *get_room_blocks(u16 index)
{
    return *(gRoomBlockTables + index);
}

RoomZoneTable *get_room_zones(u16 index)
{
    return *(gRoomZoneTables + index);
}

/* The sprites the objects of a list need, and how many. */
void *room_objs_sprites(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = header[0] & 0x3F;
    return header - ((header[3] << 8) | header[2]);
}

/* The palettes the objects of a list need, and how many. */
void *room_objs_palettes(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = ((header[1] << 2) | (header[0] >> 6)) & 0x1F;
    return header - ((header[5] << 8) | header[4]);
}

u8 room_objs_count(u16 objList, u8 *count)
{
    u8 *header = *(gRoomObjLists + objList);

    *count = header[1] >> 3;
    return *count;
}

/* The enum FieldObjType of entry `index` of a room's list; the first two are the bros. */
u32 room_objs_type(u16 objList, u8 index)
{
    if (index <= 1)
        return FIELD_OBJ_BRO;

    u8 *header = *(gRoomObjLists + objList);
    const ObjDef *def = (const ObjDef *)(header - ((header[7] << 8) | header[6])) + index;
    return (def->flags[2] >> 3) & 7;
}

/* Looks for a second body for the enemy's sprite. Returns 1 and its number in the body table when it has
 * one. */
bool enemy_find_body_def(u16 objList, u8 *index, FieldObj *obj)
{
    u8 *header = *(gRoomObjLists + objList);
    u16 *sprites = (u16 *)(header - ((header[3] << 8) | header[2]));
    const EnemyBodyDef *def = gEnemyBodyDefs;

    u16 sprite = sprites[obj->spriteKindIndex];
    u16 bodySprite = def->sprite[1] << 8 | def->sprite[0];
    for (*index = 0; bodySprite != 0; (*index)++)
    {
        if (bodySprite == sprite)
            return true;

        def++;
        bodySprite = def->sprite[1] << 8 | def->sprite[0];
    }

    return false;
}
