/* What a room is filled with: palettes, sprites, objects and blocks; also its save image and the popups over
 * the bros. */

#include "global.h"
#include "field/enemies/enemy_class.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/overlay_obj.h"
#include "field/room_build.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/bean_spot.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "struct/water_shot.h"
#include "system/heap.h"
#include "system/save_slots.h"
#include "system/sound.h"

extern const u8 gHeapTagBro[];
extern const u8 gHeapTagFieldChar[];
extern const u8 gHeapTagBoard[];
extern const u8 gHeapTagEnemy[];
extern const u8 gHeapTagBarrel[];
extern const u8 gHeapTagRock[];
extern const u8 gHeapTagFieldScreenObj[];
extern const u8 gHeapTagBlock[];
extern const u8 gHeapTagWaterShot[];

/* Writes what the save file keeps of the room: how the bros act together, and where each of them is. */
void room_write_save(struct Room *obj)
{
    struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
    struct SaveBro *lead;
    struct SaveBro *partner;

    saved->cameraFollows = obj->cameraFollows;
    saved->maySwitch = obj->maySwitch;
    saved->playerSteers = obj->playerSteers;
    saved->leader = obj->leader;
    saved->joinsOnTouch = obj->joinsOnTouch;
    saved->together = obj->together;
    saved->waterShots = obj->waterShots;
    saved->pairMove = obj->pairMove;
    saved->cameraTarget = obj->cameraTarget;
    saved->switching = obj->switching;
    saved->joinsOnLeave = obj->joinsOnLeave;
    saved->keyMask = gKeySoundMask;

    lead = &saved->bros[obj->leader];
    lead->room = obj->room;
    lead->dir = obj->front->dir;
    lead->x = obj->front->posX / 0x100;
    lead->y = obj->front->posY / 0x100;
    lead->z = obj->front->posZ / 0x100;
    lead->zOffset = obj->front->zOffset / 0x100;

    partner = &saved->bros[obj->leader ^ 1];
    if (obj->leftBro == NO_BRO_LEFT)
    {
        partner->room = obj->room;
        partner->dir = obj->back->dir;
        partner->x = obj->back->posX / 0x100;
        partner->y = obj->back->posY / 0x100;
        partner->z = obj->back->posZ / 0x100;
        partner->zOffset = obj->back->zOffset / 0x100;
    }
    else
    {
        s32 dir;

        partner->room = obj->leftBroRoom;
        dir = obj->leftBroDir;
        ((s8 *)partner)[2] = (((s8 *)partner)[2] & ~7) | dir;
        partner->x = obj->leftBroX / 0x100;
        partner->y = obj->leftBroY / 0x100;
        partner->z = obj->leftBroZ / 0x100;
        partner->zOffset = obj->leftBroZOffset / 0x100;
    }
}

/* The number of the bean spot the bro stands on, with 0x80 added if he is only near it, or -1. Mario finds
 * only the hidden ones. */
u32 room_find_bean_spot(struct Room *obj, struct FieldObj *entry)
{
    struct BeanSpot *e;
    s32 i;
    s16 px;
    s16 py;
    s16 tag;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;

    if (obj->beanSpotCount != 0)
    {
        e = obj->beanSpots;
        px = entry->posX / 0x100;
        py = entry->posY / 0x100;
        tag = entry->posZ / 0x800;
        for (i = 0; i < obj->beanSpotCount; e++, i++)
        {
            if (e->dug)
                continue;
            if (entry->zOffset != 0)
                continue;
            if (tag != e->tileZ)
                continue;
            if (entry->index != 1 && !e->hidden)
                continue;
            left = e->tileX << 4;
            right = left + 0xF;
            top = e->tileY << 4;
            bottom = top + 0xF;
            left += 4;
            right -= 4;
            top += 7;
            if (px >= left && px <= right && py >= top && py <= bottom)
                return i;
            left -= 8;
            right += 8;
            top -= 8;
            bottom += 8;
            if (px >= left && px <= right && py >= top && py <= bottom)
                return i | 0x80;
        }
    }
    return -1;
}

extern u8 gPopupSounds[];

/* Shows picture `count` (1-4, 0: none) rising from a place in the room, such as the number of coins from a
 * block. If all popups are in use, the one that is furthest on is replaced. */
void room_show_popup(struct Room *obj, s32 x, s32 y, s32 z, s32 h, s32 count, BoolArg unused, BoolArg sound)
{
    struct RoomPopup *slot;
    s32 i;
    s32 furthest;
    s32 picture;
    u8 withSound = sound.value;

    if (count == 0)
        return;
    slot = NULL;
    picture = count - 1;
    for (i = 0; i < ROOM_POPUPS; i++)
    {
        if (obj->gfx->popups[i].sprite->flags.hidden)
        {
            slot = &obj->gfx->popups[i];
            break;
        }
    }
    if (slot == NULL)
    {
        furthest = -1;
        for (i = 0; i < ROOM_POPUPS; i++)
        {
            if (obj->gfx->popups[i].sprite->frame > furthest)
            {
                slot = &obj->gfx->popups[i];
                furthest = obj->gfx->popups[i].sprite->frame;
            }
        }
    }
    x /= 256;
    y = (y - z - h) / 256;
    sprite_set_anim(slot->sprite, picture, 0, NULL, 0);
    sprite_enlist(slot->sprite);
    slot->sprite->flags.mode = ANIM_VANISH;
    slot->sprite->depth = 0x800 - y;
    slot->sprite->priority.prio0 = 1;
    slot->x = x;
    slot->y = y;
    if (withSound)
        play_sound(gPopupSounds[count], -1);
}

extern u8 *gItemMessageStart;

/* Writes the message that names an item from a block and shows it in a moment. Coins and the like (kinds
 * 0-3) have none. */
void room_build_item_message(struct Room *obj, u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = NULL;
    u8 *dst;
    u8 *prefix;
    u32 offset;
    u32 table;

    if (kind - 4 <= 7)
    {
        offset = id * sizeof(struct ItemEntry);
        table = (u32)gItemTable;
        table += 0xC; /* names */
        name = *(*(u8 ****)(offset + table))[gSys.lang];
    }
    else if ((s32)kind > 11)
    {
        name = *(&gBeanTable->names)[id * 3][gSys.lang];
    }
    if (name != NULL)
    {
        field_script_clear_text_box(obj->script);
        dst = obj->gfx->message;
        prefix = gItemMessageStart;
        while (*prefix != 0)
            *dst++ = *prefix++;
        while (*name != 0)
            name++;
        name++;
        while (*name != 0)
            *dst++ = *name++;
        *dst++ = 0xFF;
        *dst++ = 0xC;
        *dst++ = 0x1E;
        *dst++ = 0xFF;
        *dst = 0xA;
        dst[1] = 0;
        obj->messageAtBottom = flag;
        obj->messageDelay = 20;
    }
}

/* Loads the palettes of the room's objects, of the bros in the barrel or the water, and the shared ones. */
void room_load_palettes(struct Room *obj, u16 id)
{
    u16 slotMask;
    u16 *palId;
    s32 i;

    palId = obj->paletteList = (u16 *)room_objs_palettes(id, &obj->paletteCount);
    for (i = 0; i < obj->paletteCount; i++, palId++)
        obj_palettes_load(0, *palId, 0, 0, 0, &slotMask, -1);
    if (obj->pairMove == PAIR_MOVE_BARREL)
        obj_palettes_load(0, 0x1003, 0, 0, 0, &slotMask, 0xC);
    else if (obj->pairMove == PAIR_MOVE_WATER)
        obj_palettes_load(0, 0x1004, 0, 0, 0, &slotMask, 0xC);
    obj_palettes_load(0, 0x8003, 0, 0, 0, &slotMask, 0xD);
    obj_palettes_load(0, 0x8000, 0, 0, 0, &slotMask, 0xE);
    obj_palettes_load(0, 0x8001, 0, 0, 0, &slotMask, 0xF);
}

/* Creates the sprites of the popups and of all objects, the leading bro first. */
void room_create_sprites(struct Room *obj, u16 def)
{
    struct Sprite *sprite;
    s32 i;
    struct FieldObj *e;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        sprite = sprite_new(0, 0x8009, 1, -1, -1, -1, -1);
        obj->gfx->popups[i].sprite = sprite;
        sprite_set_anim(sprite, 0, -1, NULL, 0);
    }

    OBJ_CALL(obj->entries[obj->leader], createSprite, obj->spriteList, obj->paletteList, obj->fader);
    e = obj->entries[obj->leader ^ 1];
    if (e != NULL)
    {
        OBJ_CALL(e, createSprite, obj->spriteList, obj->paletteList, obj->fader);
    }
    for (i = 2; i < obj->entryCount; i++)
    {
        OBJ_CALL(obj->entries[i], createSprite, obj->spriteList, obj->paletteList, obj->fader);
    }
    for (i = 0; i < ROOM_SHOTS; i++)
        shot_create_sprite(obj->shots[i]);
}

static inline void set_entry(struct Room *room, s32 index, struct FieldObj *entry)
{
    room->entries[index] = entry;
}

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
            set_entry(obj, index, entry);
            break;
        case FIELD_OBJ_CHAR:
            set_entry(obj, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagFieldChar, 1), def, index));
            if (obj->charStart == 0)
                obj->charStart = index;
            obj->charCount++;
            break;
        case FIELD_OBJ_BOARD:
            set_entry(obj, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBoard, 1), def, index));
            if (obj->boardStart == 0)
                obj->boardStart = index;
            obj->boardCount++;
            break;
        case FIELD_OBJ_ENEMY:
            set_entry(
                obj, index,
                enemy_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemy, 1), def, index));
            if (obj->entries[index]->u.enemy.body != NULL)
                obj->entries[index]->u.enemy.body->index = index;
            if (obj->enemyStart == 0)
                obj->enemyStart = index;
            obj->enemyCount++;
            break;
        case FIELD_OBJ_BARREL:
            set_entry(obj, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBarrel, 1), def, index));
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
            set_entry(obj, index, entry);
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
        obj->shots[slot] = NEW(shot_init(heap_new(sizeof(struct WaterShot), 1, gHeapTagWaterShot, 1), slot));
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
            item = block_init_from_map(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjBlock), 1, gHeapTagMapBlock, 1),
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
