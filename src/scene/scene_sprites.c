/* Writes the room into the save file, finds beans in the ground, and shows what a block gave. */

#include "global.h"
#include "struct/script.h"
#include "struct/save_file.h"
#include "struct/stack_arg.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "effect/effect_state.h"
#include "scene/scene_sprites.h"
#include "struct/sys.h"
#include "struct/items.h"
#include "system/save_slots.h"
#include "struct/room.h"
#include "struct/bean_spot.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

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
void room_show_popup(struct Room *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused, ByteArg sound)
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
        if (obj->gfx->popups[i].sprite->flags.bits.hidden)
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
    slot->sprite->flags.bits.mode = ANIM_VANISH;
    slot->sprite->depth = 0x800 - y;
    slot->sprite->priority.bits.prio0 = 1;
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
    {
        obj_palettes_load(0, *palId, 0, 0, 0, &slotMask, -1);
    }
    if (obj->pairMove == PAIR_MOVE_BARREL)
    {
        obj_palettes_load(0, 0x1003, 0, 0, 0, &slotMask, 0xC);
    }
    else if (obj->pairMove == PAIR_MOVE_WATER)
    {
        obj_palettes_load(0, 0x1004, 0, 0, 0, &slotMask, 0xC);
    }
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
