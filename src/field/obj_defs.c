/* The definitions of the objects, enemies, zones and blocks of a room, and making an object from one. */

#include "global.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "struct/area_entry.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"

/* The second bodies of enemies: 9 bytes each (sprite, box, box with the map, shadow), a zero sprite ends
 * them */
extern const u8 gTeeheeValleyRodsAndOrbsAnim[];

#define ENEMY_BODY_DEFS (gTeeheeValleyRodsAndOrbsAnim + 0x15E1E)
#define ENEMY_BODY_DEF_SIZE 9

/* Sets up an object from entry `index` of a room's list. Each axis of its place is a tile and a signed 5-bit
 * offset in pixels. */
struct FieldObj *obj_load_def(u16 objList, u8 index, struct FieldObj *obj)
{
    u8 *entry;
    s32 offsetX;
    s32 offsetY;
    s32 offsetZ;
    s32 x;
    s32 y;
    s32 z;
    u32 enabled;
    u32 number;

    entry = ROOM_OBJS_DEFS(*(gRoomObjLists + objList)) + index * OBJ_DEF_SIZE;
    offsetX = entry[3] & 0x1F;
    x = PIXELS(CELL_PIXELS(entry[0]) + ((entry[3] & 0x10) ? NEGATIVE_OFFSET(offsetX) : offsetX));
    offsetY = entry[4] & 0x1F;
    y = PIXELS(CELL_PIXELS(entry[1]) + ((entry[4] & 0x10) ? NEGATIVE_OFFSET(offsetY) : offsetY));
    offsetZ = ((entry[4] >> 2) & 0x18) | (entry[3] >> 5);
    z = PIXELS((entry[2] & 0x7F) * 8 + ((entry[4] & 0x40) ? NEGATIVE_OFFSET(offsetZ) : offsetZ));
    obj_place(obj, x, y, z, 1, 0);
    enabled = entry[0x10] & 1;
    obj->active = enabled;
    obj->visible = enabled;
    FIELD_OBJ_SET(obj, trigger, (entry[0x10] >> 1) & 7)
    FIELD_OBJ_SET(obj, turnsToBro, (entry[0x10] >> 4) & 1)
    FIELD_OBJ_SET(obj, solidToBros, (entry[0x10] >> 5) & 1)
    FIELD_OBJ_SET(obj, stoppedByBros, (entry[0x10] >> 6) & 1)
    obj->touchable = (entry[0x10] >> 7) & 1;
    FIELD_OBJ_SET(obj, stoppedByObjs, entry[0x11] & 1)
    FIELD_OBJ_SET(obj, solidToObjs, (entry[0x11] >> 1) & 1)
    FIELD_OBJ_SET(obj, stoppedByTiles, (entry[0x11] >> 2) & 1)
    FIELD_OBJ_SET(obj, autoPriority, (entry[0x11] >> 3) & 1)
    FIELD_OBJ_SET(obj, allowsActions, (entry[0x12] >> 7) & 1)
    FIELD_OBJ_SET(obj, airborne, (entry[0x11] >> 4) & 1)
    FIELD_OBJ_SET(obj, followsFloor, (entry[0x11] >> 5) & 1)
    FIELD_OBJ_SET(obj, activeOffscreen, (entry[0x11] >> 6) & 1)
    FIELD_OBJ_SET(obj, type, (entry[0x12] >> 3) & 7)
    FIELD_OBJ_SET(obj, ownPaletteAnim, (entry[0x11] >> 7) & 1)
    obj->standable = (entry[0x12] >> 6) & 1;
    number = entry[5] & 0x7F;
    obj->spriteKindIndex = (number == 0x7F) ? 0xFF : number;
    number = entry[6] & 0x3F;
    obj->spriteExtraIndex = (number == 0x3F) ? 0xFF : number;
    FIELD_OBJ_SET(obj, hasTileMap, (entry[2] >> 7) & 1);
    obj->defaultRecord = entry[7];
    obj->defWord0 = DEF_WORD(entry + 8);
    obj->defWord1.word = OBJ_DEF_WORD1(entry);
    if ((obj->shadowKind = entry[0x12] & 7) == SHADOW_NONE)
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
    const u8 *entry;

    entry = ENEMY_BODY_DEFS + index * ENEMY_BODY_DEF_SIZE;
    obj->active = 0;
    obj->visible = 0;
    obj->tileBoxWidth = PIXELS(entry[5]);
    obj->tileBoxHeight = PIXELS(entry[6]);
    obj->tileBoxDepth = PIXELS(entry[7]);
    obj->boxWidth = PIXELS(entry[2]);
    obj->boxHeight = PIXELS(entry[3]);
    obj->boxDepth = PIXELS(entry[4]);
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
    if ((obj->shadowKind = entry[0x12] & 7) == SHADOW_NONE)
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
    u8 *entry;
    u16 sprite;
    u16 bodySprite;

    sprites = (u16 *)ROOM_OBJS_SPRITES(*(gRoomObjLists + objList));
    entry = (u8 *)(ENEMY_BODY_DEFS);
    sprite = sprites[obj->spriteKindIndex];
    bodySprite = entry[1] << 8 | entry[0];
    for (*index = 0; bodySprite != 0; (*index)++)
    {
        if (bodySprite == sprite)
            return true;
        entry += ENEMY_BODY_DEF_SIZE;
        bodySprite = entry[1] << 8 | entry[0];
    }
    return false;
}

/* The enum FieldObjType of entry `index` of a room's list; the first two are the bros. */
u32 room_objs_type(u16 objList, u8 index)
{
    u8 *defs;
    u8 *def;

    if (index <= 1)
        return FIELD_OBJ_BRO;
    defs = ROOM_OBJS_DEFS(*(gRoomObjLists + objList));
    def = defs + index * OBJ_DEF_SIZE;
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
