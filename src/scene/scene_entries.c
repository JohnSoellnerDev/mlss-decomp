/* Makes the objects of a room: the ones of its object list and the blocks of its map. */

#include "global.h"
#include "field/hit_block.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "scene/scene_entries.h"
#include "globals.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/water_shot.h"

extern const u8 gHeapTagBro[];
extern const u8 gHeapTagFieldChar[];
extern const u8 gHeapTagBoard[];
extern const u8 gHeapTagEnemy[];
extern const u8 gHeapTagBarrel[];
extern const u8 gHeapTagRock[];
extern const u8 gHeapTagFieldScreenObj[];
extern const u8 gHeapTagBlock[];
extern const u8 gHeapTagWaterShot[];

/* Makes the objects of object list `def`. The list has the objects of one type next to each other, so the
 * room notes where each type starts and how many it has. Entries 0 and 1 are the bros. A rock that was
 * broken before is not there any more. */
void room_build_entries(struct Room *obj, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstWalker;
    struct FieldObj *entry;

    room_objs_count(def, &obj->entryCount);
    obj->charStart = 0;
    obj->charCount = 0;
    obj->enemyStart = 0;
    obj->enemyCount = 0;
    obj->blockStart = 0;
    obj->blockCount = 0;
    obj->rockStart = 0;
    obj->rockCount = 0;
    obj->barrelStart = 0;
    obj->barrelCount = 0;
    obj->screenStart = 0;
    obj->screenCount = 0;
    obj->boardStart = 0;
    obj->boardCount = 0;

    for (index = 0; index < obj->entryCount; index++)
    {
        kind = room_objs_type(def, index);
        switch (kind)
        {
        case FIELD_OBJ_BRO:
            entry = bro_init(heap_new(sizeof(struct FieldObj), 1, gHeapTagBro, 1), def, index);
            if (obj->underwater)
                obj_set_speeds(entry, 0x100, 0x100, 0xD2, 0xD);
            else
                obj_set_speeds(entry, 0x200, 0x200, 0x52C, 0x75);
            entry->u.bro.button = &obj->buttons[index];
            obj->entries[index] = entry;
            break;
        case FIELD_OBJ_CHAR:
            obj->entries[index] = obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagFieldChar, 1), def, index);
            if (obj->charStart == 0)
                obj->charStart = index;
            obj->charCount++;
            break;
        case FIELD_OBJ_BOARD:
            obj->entries[index] = obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBoard, 1), def, index);
            if (obj->boardStart == 0)
                obj->boardStart = index;
            obj->boardCount++;
            break;
        case FIELD_OBJ_ENEMY:
            obj->entries[index] =
                enemy_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemy, 1), def, index);
            if (obj->entries[index]->u.enemy.body != NULL)
                obj->entries[index]->u.enemy.body->index = index;
            if (obj->enemyStart == 0)
                obj->enemyStart = index;
            obj->enemyCount++;
            break;
        case FIELD_OBJ_BARREL:
            obj->entries[index] = obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBarrel, 1), def, index);
            if (obj->barrelStart == 0)
                obj->barrelStart = index;
            obj->barrelCount++;
            break;
        case FIELD_OBJ_ROCK:
            entry = obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagRock, 1), def, index);
            if (test_flag(gGameVars->roomFlags, NULL, FLAG_ROCK_BROKEN(entry->defWord1.bits.flagId)) == 1)
            {
                entry->active = 0;
                entry->visible = 0;
            }
            entry->stopsBuried = 1;
            obj->entries[index] = entry;
            if (obj->rockStart == 0)
                obj->rockStart = index;
            obj->rockCount++;
            break;
        case FIELD_OBJ_SCREEN:
            obj->entries[index] =
                overlay_obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagFieldScreenObj, 1), def, index);
            if (obj->screenStart == 0)
                obj->screenStart = index;
            obj->screenCount++;
            break;
        case FIELD_OBJ_BLOCK:
            obj->entries[index] =
                block_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjBlock), 1, gHeapTagBlock, 1), def, index);
            if (obj->blockStart == 0)
                obj->blockStart = index;
            obj->blockCount++;
            break;
        default:
            obj->entries[index] = NULL;
            break;
        }
        obj->entries[index]->savedSolidToBros = obj->entries[index]->solidToBros;
        obj->entries[index]->animSpeed = 0x10 >> obj->underwater;
        obj->entries[index]->index = index;
    }

    obj->entries[obj->leader]->u.bro.leads = 1;
    firstWalker = obj->charStart;
    if (firstWalker == 0)
    {
        firstWalker = obj->boardStart;
        if (firstWalker == 0)
            firstWalker = obj->enemyStart;
    }
    obj->walkerStart = firstWalker;
    obj->walkerCount = obj->charCount + obj->boardCount + obj->enemyCount;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
        obj->shots[slot] = shot_init(heap_new(sizeof(struct WaterShot), 1, gHeapTagWaterShot, 1), slot);
}

extern const u8 gHeapTagMapBlock[];

/* Makes the blocks of the map and notes the places where beans are buried. The table starts with its entries
 * (8 bytes each); its address points behind them, to the number of entries, the number of the first one and
 * the way back to it. */
void room_build_blocks(struct Room *room)
{
    u8 *header;
    u8 *block;
    u16 blockId;
    s32 count;
    s32 i;
    u8 type;
    struct FieldObj *item;
    u32 tag;

    header = room->blockTable;
    blockId = (header[2] << 8) | header[1];
    count = header[0];
    block = header - ((header[4] << 8) | header[3]);
    room->beanSpotCount = 0;
    for (i = 0; i < count; i++, blockId++, block += 8)
    {
        type = block[0];
        switch (type & ~0x10)
        {
        case 0:
        case 0x20:
        case 0x40:
            item =
                block_init_from_map(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjBlock), 1, gHeapTagMapBlock, 1),
                                    block, blockId, -1, -1);
            if ((type & 0x10) && item->u.block.hittable)
                item->visible = 0;
            item->index = room->entryCount;
            room->entries[room->entryCount] = item;
            if (room->blockStart == 0)
                room->blockStart = room->entryCount;
            room->blockCount++;
            room->entryCount++;
            break;
        case 0xA0:
        case 0xC0:
            room->beanSpots[room->beanSpotCount].hidden = type != 0xA0;
            room->beanSpots[room->beanSpotCount].dug =
                test_flag(gGameVars->roomFlags, NULL, FLAG_BLOCK_HIT(blockId));
            room->beanSpots[room->beanSpotCount].tileX = block[1];
            room->beanSpots[room->beanSpotCount].tileY = block[2];
            room->beanSpots[room->beanSpotCount].tileZ = tag =
                (block[3] & 0x7F) + ((((block[5] & 0x20) ? 0xFFFFFFE0 : 0) | (block[5] >> 1)) >> 3);
            room->beanSpots[room->beanSpotCount].flagId = blockId;
            room->beanSpots[room->beanSpotCount].data = block;
            room->beanSpotCount++;
            break;
        }
    }
}
