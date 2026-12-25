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
#include "struct/text_obj.h"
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

/* The byte of SaveBro.dir. `partner->dir = room->leftBroDir` masks the direction once more. */
#define SAVED_DIR_BYTE(bro) (((s8 *)(bro))[2])

/* Writes what the save file keeps of the room: how the bros act together, and where each of them is. */
void room_write_save(struct Room *room)
{
    struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
    struct SaveBro *lead;
    struct SaveBro *partner;

    saved->cameraFollows = room->cameraFollows;
    saved->maySwitch = room->maySwitch;
    saved->playerSteers = room->playerSteers;
    saved->leader = room->leader;
    saved->joinsOnTouch = room->joinsOnTouch;
    saved->together = room->together;

    saved->waterShots = room->waterShots;
    saved->pairMove = room->pairMove;
    saved->cameraTarget = room->cameraTarget;
    saved->switching = room->switching;
    saved->joinsOnLeave = room->joinsOnLeave;
    saved->keyMask = gKeySoundMask;

    lead = &saved->bros[room->leader];
    lead->room = room->room;
    lead->dir = room->front->dir;
    lead->x = TO_PIXELS(room->front->posX);
    lead->y = TO_PIXELS(room->front->posY);
    lead->z = TO_PIXELS(room->front->posZ);
    lead->zOffset = TO_PIXELS(room->front->zOffset);

    partner = &saved->bros[room->leader ^ 1];

    if (room->leftBro == NO_BRO_LEFT)
    {
        partner->room = room->room;
        partner->dir = room->back->dir;
        partner->x = TO_PIXELS(room->back->posX);
        partner->y = TO_PIXELS(room->back->posY);
        partner->z = TO_PIXELS(room->back->posZ);
        partner->zOffset = TO_PIXELS(room->back->zOffset);
    }
    else
    {
        s32 dir;

        partner->room = room->leftBroRoom;
        dir = room->leftBroDir;
        SAVED_DIR_BYTE(partner) = (SAVED_DIR_BYTE(partner) & ~7) | dir;
        partner->x = TO_PIXELS(room->leftBroX);
        partner->y = TO_PIXELS(room->leftBroY);
        partner->z = TO_PIXELS(room->leftBroZ);
        partner->zOffset = TO_PIXELS(room->leftBroZOffset);
    }
}

/* The number of the bean spot the bro stands on, with 0x80 added if he is only near it, or -1. Mario finds
 * only the hidden ones. */
u32 room_find_bean_spot(struct Room *room, struct FieldObj *entry)
{
    struct BeanSpot *spot;
    s32 i;
    s16 x;
    s16 y;
    s16 tileZ;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;

    if (room->beanSpotCount != 0)
    {
        spot = room->beanSpots;
        x = TO_PIXELS(entry->posX);
        y = TO_PIXELS(entry->posY);
        tileZ = entry->posZ / PIXELS(8);

        for (i = 0; i < room->beanSpotCount; spot++, i++)
        {
            if (spot->dug)
                continue;
            if (entry->zOffset != 0)
                continue;
            if (tileZ != spot->tileZ)
                continue;
            if (entry->index != 1 && !spot->hidden)
                continue;

            left = CELL_PIXELS(spot->tileX);
            right = left + 15;
            top = CELL_PIXELS(spot->tileY);
            bottom = top + 15;
            left += 4;
            right -= 4;
            top += 7;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return i;

            left -= 8;
            right += 8;
            top -= 8;
            bottom += 8;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return i | BEAN_SPOT_NEAR;
        }
    }

    return -1;
}

extern u8 gPopupSounds[];

/* Shows what comes out of a block or the ground (enum DropKind) rising from a place in the room. If all
 * popups are in use, the one that is furthest on is replaced. */
void room_show_popup(struct Room *room, s32 x, s32 y, s32 z, s32 h, s32 drop, BoolArg unused, BoolArg sound)
{
    struct RoomPopup *slot;
    s32 i;
    s32 furthest;
    s32 picture;
    u8 withSound = sound.value;

    if (drop == DROP_NOTHING)
        return;

    slot = NULL;
    picture = drop - 1;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        if (room->gfx->popups[i].sprite->flags.hidden)
        {
            slot = &room->gfx->popups[i];
            break;
        }
    }

    if (slot == NULL)
    {
        furthest = -1;
        for (i = 0; i < ROOM_POPUPS; i++)
        {
            if (room->gfx->popups[i].sprite->frame > furthest)
            {
                slot = &room->gfx->popups[i];
                furthest = room->gfx->popups[i].sprite->frame;
            }
        }
    }

    x = TO_PIXELS(x);
    y = TO_PIXELS(y - z - h);
    sprite_set_anim(slot->sprite, picture, 0, NULL, 0);
    sprite_enlist(slot->sprite);
    slot->sprite->flags.mode = ANIM_VANISH;
    slot->sprite->depth = 2048 - y;
    slot->sprite->priority.prio0 = 1;
    slot->x = x;
    slot->y = y;

    if (withSound)
        play_sound(gPopupSounds[drop], -1);
}

extern u8 *gItemMessageStart;

/* Writes the message that names an item from a block and shows it in a moment. Coins
 * have none. */
void room_build_item_message(struct Room *room, u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = NULL;
    u8 *dst;
    u8 *prefix;
    u32 offset;
    u32 names;

    if (kind >= DROP_MUSHROOM && kind <= DROP_GREEN_PEPPER)
    {
        /* gItemTable[id].names[gSys.lang][0], which loads the address of the table before the offset */
        offset = id * sizeof(struct ItemEntry);
        names = (u32)gItemTable;
        names += 12;
        name = *(*(u8 ****)(offset + names))[gSys.lang];
    }
    else if ((s32)kind >= DROP_BEAN)
    {
        name = *(&gBeanTable->names)[id * 3][gSys.lang];
    }

    if (name != NULL)
    {
        field_script_clear_text_box(room->script);
        dst = room->gfx->message;
        prefix = gItemMessageStart;
        while (*prefix != 0)
            *dst++ = *prefix++;

        while (*name != 0)
            name++;

        name++;
        while (*name != 0)
            *dst++ = *name++;

        *dst++ = TEXT_COMMAND;
        *dst++ = TEXT_CODE_WAIT;
        *dst++ = 30;
        *dst++ = TEXT_COMMAND;
        *dst = TEXT_CODE_RETURN;
        dst[1] = 0;
        room->messageAtBottom = flag;
        room->messageDelay = 20;
    }
}

/* Loads the palettes of the room's objects, of the bros in the barrel or the water, and the shared ones. */
void room_load_palettes(struct Room *room, u16 id)
{
    u16 slotMask;
    u16 *palId;
    s32 i;

    palId = room->paletteList = (u16 *)room_objs_palettes(id, &room->paletteCount);
    for (i = 0; i < room->paletteCount; i++, palId++)
        obj_palettes_load(0, *palId, 0, 0, 0, &slotMask, -1);

    if (room->pairMove == PAIR_MOVE_BARREL)
        obj_palettes_load(0, PALETTES_BARREL, 0, 0, 0, &slotMask, 12);
    else if (room->pairMove == PAIR_MOVE_WATER)
        obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &slotMask, 12);

    obj_palettes_load(0, PALETTES_POPUPS, 0, 0, 0, &slotMask, 13);
    obj_palettes_load(0, PALETTES_SIGNS, 0, 0, 0, &slotMask, 14);
    obj_palettes_load(0, PALETTES_BUBBLES, 0, 0, 0, &slotMask, 15);
}

/* Creates the sprites of the popups and of all objects, the leading bro first. */
void room_create_sprites(struct Room *room, u16 def)
{
    struct Sprite *sprite;
    s32 i;
    struct FieldObj *e;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        sprite = sprite_new(0, SPRITE_POPUPS, 1, -1, -1, -1, -1);
        room->gfx->popups[i].sprite = sprite;
        sprite_set_anim(sprite, 0, -1, NULL, 0);
    }

    OBJ_CALL(room->entries[room->leader], createSprite, room->spriteList, room->paletteList, room->fader);
    e = room->entries[room->leader ^ 1];
    if (e != NULL)
    {
        OBJ_CALL(e, createSprite, room->spriteList, room->paletteList, room->fader);
    }

    for (i = 2; i < room->entryCount; i++)
    {
        OBJ_CALL(room->entries[i], createSprite, room->spriteList, room->paletteList, room->fader);
    }

    for (i = 0; i < ROOM_SHOTS; i++)
        shot_create_sprite(room->shots[i]);
}

static inline void set_entry(struct Room *room, s32 index, struct FieldObj *entry)
{
    room->entries[index] = entry;
}

/* Makes the objects of object list `def`. The list has the objects of one type next to each other, so the
 * room notes where each type starts and how many it has. Entries 0 and 1 are the bros. A rock that was
 * broken before is not there any more. */
void room_build_entries(struct Room *room, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstWalker;
    struct FieldObj *entry;

    room_objs_count(def, &room->entryCount);

    room->charStart = 0;
    room->charCount = 0;
    room->enemyStart = 0;
    room->enemyCount = 0;
    room->blockStart = 0;
    room->blockCount = 0;

    room->rockStart = 0;
    room->rockCount = 0;
    room->barrelStart = 0;
    room->barrelCount = 0;
    room->screenStart = 0;
    room->screenCount = 0;
    room->boardStart = 0;
    room->boardCount = 0;

    for (index = 0; index < room->entryCount; index++)
    {
        kind = room_objs_type(def, index);
        switch (kind)
        {
        case FIELD_OBJ_BRO:
            entry = bro_init(heap_new(sizeof(struct FieldObj), 1, gHeapTagBro, 1), def, index);

            if (room->underwater)
                obj_set_speeds(entry, FIXED(1), FIXED(1), 210, 13);
            else
                obj_set_speeds(entry, FIXED(2), FIXED(2), FIXED(5.172), DEFAULT_GRAVITY);

            entry->u.bro.button = &room->buttons[index];
            set_entry(room, index, entry);
            break;

        case FIELD_OBJ_CHAR:
            set_entry(room, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagFieldChar, 1), def, index));
            if (room->charStart == 0)
                room->charStart = index;
            room->charCount++;
            break;

        case FIELD_OBJ_BOARD:
            set_entry(room, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBoard, 1), def, index));
            if (room->boardStart == 0)
                room->boardStart = index;
            room->boardCount++;
            break;

        case FIELD_OBJ_ENEMY:
            set_entry(
                room, index,
                enemy_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjEnemy), 1, gHeapTagEnemy, 1), def, index));

            if (room->entries[index]->u.enemy.body != NULL)
                room->entries[index]->u.enemy.body->index = index;
            if (room->enemyStart == 0)
                room->enemyStart = index;
            room->enemyCount++;
            break;

        case FIELD_OBJ_BARREL:
            set_entry(room, index, obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagBarrel, 1), def, index));
            if (room->barrelStart == 0)
                room->barrelStart = index;
            room->barrelCount++;
            break;

        case FIELD_OBJ_ROCK:
            entry = obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagRock, 1), def, index);
            if (GAME_FLAG(FLAG_ROCK_BROKEN(entry->defWord1.bits.flagId)) == 1)
            {
                entry->active = 0;
                entry->visible = 0;
            }

            entry->stopsBuried = 1;
            set_entry(room, index, entry);
            if (room->rockStart == 0)
                room->rockStart = index;
            room->rockCount++;
            break;

        case FIELD_OBJ_SCREEN:
            room->entries[index] =
                overlay_obj_init(heap_new(FIELD_OBJ_SIZE, 1, gHeapTagFieldScreenObj, 1), def, index);
            if (room->screenStart == 0)
                room->screenStart = index;
            room->screenCount++;
            break;

        case FIELD_OBJ_BLOCK:
            room->entries[index] =
                block_init(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjBlock), 1, gHeapTagBlock, 1), def, index);
            if (room->blockStart == 0)
                room->blockStart = index;
            room->blockCount++;
            break;

        default:
            room->entries[index] = NULL;
            break;
        }

        room->entries[index]->savedSolidToBros = room->entries[index]->solidToBros;
        room->entries[index]->animSpeed = ANIM_SPEED(1) >> room->underwater;
        room->entries[index]->index = index;
    }

    room->entries[room->leader]->u.bro.leads = 1;
    firstWalker = room->charStart;
    if (firstWalker == 0)
    {
        firstWalker = room->boardStart;
        if (firstWalker == 0)
            firstWalker = room->enemyStart;
    }

    room->walkerStart = firstWalker;
    room->walkerCount = room->charCount + room->boardCount + room->enemyCount;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
        room->shots[slot] = NEW(shot_init(heap_new(sizeof(struct WaterShot), 1, gHeapTagWaterShot, 1), slot));
}

extern const u8 gHeapTagMapBlock[];

/* Makes the blocks of the map and notes the places where beans are buried. The table starts with its entries
 * (8 bytes each); its address points behind them, to the number of entries, the number of the first one and
 * the way back to it. */
void room_build_blocks(struct Room *room)
{
    u8 *header;
    struct BlockDef *def;
    u16 blockId;
    s32 count;
    s32 i;
    u8 type;
    struct FieldObj *item;
    u32 tag;

    header = room->blockTable;
    blockId = (header[2] << 8) | header[1];
    count = header[0];
    def = (struct BlockDef *)(header - ((header[4] << 8) | header[3]));
    room->beanSpotCount = 0;

    for (i = 0; i < count; i++, blockId++, def++)
    {
        type = def->kind;
        switch (type & ~BLOCK_HIDDEN)
        {
        case 0:
        case BLOCK_PER_BRO:
        case BLOCK_SECOND_LOOK:
            item = block_init_from_map(heap_new(FIELD_OBJ_SIZE_WITH(FieldObjBlock), 1, gHeapTagMapBlock, 1),
                                       def, blockId, -1, -1);
            if ((type & BLOCK_HIDDEN) && item->u.block.hittable)
                item->visible = 0;

            item->index = room->entryCount;
            room->entries[room->entryCount] = item;
            if (room->blockStart == 0)
                room->blockStart = room->entryCount;

            room->blockCount++;
            room->entryCount++;
            break;

        case BEAN_SPOT:
        case BEAN_SPOT_HIDDEN:
            room->beanSpots[room->beanSpotCount].hidden = type != BEAN_SPOT;
            room->beanSpots[room->beanSpotCount].dug = GAME_FLAG(FLAG_BLOCK_HIT(blockId));
            room->beanSpots[room->beanSpotCount].tileX = def->cellX;
            room->beanSpots[room->beanSpotCount].tileY = def->cellY;
            room->beanSpots[room->beanSpotCount].tileZ = tag =
                (def->cellZ & 0x7F) +
                ((((def->offsets[1] & 0x20) ? (u32)-0x20 : 0) | (def->offsets[1] >> 1)) >> 3);

            room->beanSpots[room->beanSpotCount].flagId = blockId;
            room->beanSpots[room->beanSpotCount].def = def;
            room->beanSpotCount++;
            break;
        }
    }
}
