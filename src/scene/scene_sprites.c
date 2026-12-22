/* Scene object sprites: sprite entries, hit lookup, description entries, the item message,
 * palettes and sprite setup. */

#include "global.h"
#include "struct/script.h"
#include "struct/save_ctl.h"
#include "struct/save_file.h"
#include "structs.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "effect/effect_state.h"
#include "scene/scene_sprites.h"
#include "struct/sys.h"
#include "struct/item_entry.h"
#include "globals.h"
#include "struct/room.h"
#include "struct/hit_entry.h"
#include "struct/bro_slot.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

struct Desc
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 tag;
    s32 unk18;
    u8 filler1C[0x54 - 0x1C];
    u8 unk54;
};

// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.

typedef void (*EntCb)(void *view, void *sel, u32 a, u32 b);

void obj_fill_sprite_entry(struct Room *obj)
{
    struct SaveRoom *saved = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].room;
    struct SaveBro *lead;
    struct SaveBro *partner;

    saved->cameraFollows = obj->cameraFollows;
    saved->maySwitch = obj->maySwitch;
    saved->playerSteers = obj->playerSteers;
    saved->leader = obj->leader;
    saved->unk208_3 = obj->unk208_3;
    saved->together = obj->together;
    saved->waterShots = obj->waterShots;
    saved->pairMove = obj->pairMove;
    saved->cameraTarget = obj->cameraTarget;
    saved->switching = obj->switching;
    saved->unk208_7 = obj->unk208_7;
    saved->keyMask = gLinkKeyMask;

    lead = &saved->bros[obj->leader];
    lead->room = obj->room;
    lead->dir = obj->subA->dir;
    lead->x = obj->subA->posX / 0x100;
    lead->y = obj->subA->posY / 0x100;
    lead->z = obj->subA->posZ / 0x100;
    lead->zOffset = obj->subA->zOffset / 0x100;

    partner = &saved->bros[obj->leader ^ 1];
    if (obj->leftBro == 0x1F)
    {
        partner->room = obj->room;
        partner->dir = obj->subB->dir;
        partner->x = obj->subB->posX / 0x100;
        partner->y = obj->subB->posY / 0x100;
        partner->z = obj->subB->posZ / 0x100;
        partner->zOffset = obj->subB->zOffset / 0x100;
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

/*
 * Looks for the map hit block that the descriptor's point (posX, posY, in pixels) is on, among the object's hit
 * entries. Entries marked blocked are skipped, and so are non-solid entries unless desc->unk54 is 1. A point
 * inside the block's inner box returns its index; a point in the margin around it (8 pixels further out) returns
 * the index with 0x80 set. Returns -1 when no block is hit.
 */
u32 obj_find_hit_entry(struct Room *obj, struct Desc *desc)
{
    struct HitEntry *e;
    s32 i;
    s32 t;
    u16 px;
    u16 py;
    s16 tag;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;

    if (obj->hitCount != 0)
    {
        e = obj->hits;
        t = desc->posX;
        if (t < 0)
            t += 0xFF;
        px = t >> 8;
        t = desc->posY;
        if (t < 0)
            t += 0xFF;
        py = t >> 8;
        t = desc->tag;
        if (t < 0)
            t += 0x7FF;
        tag = t >> 11;
        for (i = 0; i < obj->hitCount; e++, i++)
        {
            if (e->flags & 2)
                continue;
            if (desc->unk18 != 0)
                continue;
            if (tag != e->tileZ)
                continue;
            if (desc->unk54 != 1 && !(e->flags & 1))
                continue;
            left = e->tileX << 4;
            right = left + 0xF;
            top = e->tileY << 4;
            bottom = top + 0xF;
            left += 4;
            right -= 4;
            top += 7;
            if ((s16)px >= left && (s16)px <= right && (s16)py >= top && (s16)py <= bottom)
                return i;
            left -= 8;
            right += 8;
            top -= 8;
            bottom += 8;
            if ((s16)px >= left && (s16)px <= right && (s16)py >= top && (s16)py <= bottom)
                return i | 0x80;
        }
    }
    return -1;
}

struct DescSlot
{
    struct Sprite *rec;
    s16 x;
    s16 y;
};

struct DescHolder
{
    u8 filler0[0x25C];
    struct DescSlot slots[4];
};

extern u8 gSlotByCount[];

/* Shows a description entry for `count` (1-4) of obj: uses the holder slot whose record has flags12 bit 5 set,
 * or else the one with the highest draw order (order23). It loads record count - 1 into that slot, places it at
 * (x, y - z - h) in 1/256 units, and plays the entry's sound when flagArg is set. */
void obj_draw_desc_entries(struct Room *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused,
                           ByteArg flagArg)
{
    struct DescSlot *slot;
    s32 i;
    s32 bestOrder;
    s32 recordId;
    u8 playSound;
    playSound = flagArg.value;

    if (count == 0)
        return;
    slot = NULL;
    recordId = count - 1;
    for (i = 0; i < 4; i++)
    {
        if (((struct DescHolder *)obj->table)->slots[i].rec->flags.bits.refresh)
        {
            slot = &((struct DescHolder *)obj->table)->slots[i];
            break;
        }
    }
    if (slot == NULL)
    {
        bestOrder = -1;
        for (i = 0; i < 4; i++)
        {
            if (((struct DescHolder *)obj->table)->slots[i].rec->frame > bestOrder)
            {
                slot = &((struct DescHolder *)obj->table)->slots[i];
                bestOrder = ((struct DescHolder *)obj->table)->slots[i].rec->frame;
            }
        }
    }
    x /= 256;
    y = (y - z - h) / 256;
    obj_load_record(slot->rec, recordId, 0, NULL, 0);
    obj_queue_update(slot->rec);
    slot->rec->flags.bits.mode = 2;
    slot->rec->depth = 0x800 - y;
    slot->rec->priority.bits.prio0 = 1;
    slot->x = x;
    slot->y = y;
    if (playSound)
        set_slot_value(gSlotByCount[count], -1);
}

extern u8 *gPrefixPtr;

// Writes the "got an item" message for a block's drop into the text buffer (obj->unk1C + 0x27C):
// the prefix string, then the drop's name in the current language (kinds 4-11: the item's name
// from gItemTable; kinds 12 and up: an entry of gStringTable12; kinds 0-3 have no message), then
// the control codes FF 0C 1E FF 0A. The name's first string is skipped; its second is copied.
// Sets unkFC_1 to flag and starts the message timer (unk10A) at 20.
void obj_build_message(struct Room *obj, u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = NULL;
    u8 *entry;
    u32 offset;
    u32 table;
    u8 *dst;
    u8 *prefix;
    u8 ch;

    if ((kind - 4) <= 7)
    {
        // gItemTable: 16 bytes per item, its name table at +0xC.
        offset = id << 4;
        table = (u32)gItemTable;
        table += 0xC;
    }
    else
    {
        if ((s32)kind <= 11)
            goto check;
        // gStringTable12: 12 bytes per entry, its name table first.
        offset = id << 1;
        offset += id;
        offset <<= 2;
        table = (u32)gStringTable12;
    }
    entry = (u8 *)(offset + table);
    {
        u32 lang = gSys.lang;
        u32 *names = *(u32 **)entry;
        name = *(u8 **)names[lang];
    }
check:
    if (name != NULL)
    {
        refresh_bg_layer(obj->effect31C);
        dst = (u8 *)obj->table + 0x27C;
        prefix = gPrefixPtr;
        ch = *prefix;
        if (ch != 0)
        {
            do
            {
                *dst = ch;
                prefix++;
                dst++;
                ch = *prefix;
            } while (ch != 0);
        }
        while (*name != 0)
        {
            name++;
        }
        name++;
        while (*name != 0)
        {
            *dst++ = *name++;
        }
        *dst++ = 0xFF;
        *dst++ = 0xC;
        *dst++ = 0x1E;
        *dst++ = 0xFF;
        *dst = 0xA;
        dst[1] = 0;
        obj->unkFC_1 = flag;
        obj->byte10A = 0x14;
    }
}

// Loads the object's palettes into OBJ palette slots: every palette id in the bank's list
// (any free slot), then a variant palette for unk246 kinds 0x10 and 4 into slot 12, and the
// shared palettes 0x8003, 0x8000 and 0x8001 into slots 13-15.
void obj_load_resources(struct Room *obj, u16 id)
{
    u32 slotMask;
    u16 *palId;
    s32 i;

    palId = obj->resList = (u16 *)bank_data_5bit(id, &obj->resCount);
    for (i = 0; i < obj->resCount; i++, palId++)
    {
        find_or_alloc_obj_slots(0, *palId, 0, 0, 0, &slotMask, -1);
    }
    if (obj->pairMove == PAIR_MOVE_BARREL)
    {
        find_or_alloc_obj_slots(0, 0x1003, 0, 0, 0, &slotMask, 0xC);
    }
    else if (obj->pairMove == PAIR_MOVE_WATER)
    {
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slotMask, 0xC);
    }
    find_or_alloc_obj_slots(0, 0x8003, 0, 0, 0, &slotMask, 0xD);
    find_or_alloc_obj_slots(0, 0x8000, 0, 0, 0, &slotMask, 0xE);
    find_or_alloc_obj_slots(0, 0x8001, 0, 0, 0, &slotMask, 0xF);
}

/* Sets up the scene object's sprites: creates its 4 sprite records, then runs each entry's view
 * callback, the active bro first, then the other bro, then the rest of the entries. Finally it
 * sets up the 8 attached sprites. */
void sprites_obj_setup_sprites(struct Room *obj, u16 def)
{
    void *sprite;
    s32 i;

    for (i = 0; i < 4; i++)
    {
        sprite = create_obj_de4(0, 0x8009, 1, -1, -1, -1, -1);
        *(void **)((u8 *)obj->table + 0x25C + i * 8) = sprite;
        obj_load_record(sprite, 0, -1, NULL, 0);
    }

    {
        struct FieldObj *active = obj->entries[obj->leader];
        OBJ_CALL(active, createSprite, obj->idTable, obj->resList, obj->menu314);
    }
    {
        u32 other = obj->leader;
        struct FieldObj *e;

        other ^= 1;
        e = obj->entries[other];
        if (e != NULL)
        {
            OBJ_CALL(e, createSprite, obj->idTable, obj->resList, obj->menu314);
        }
    }
    for (i = 2; i < obj->entryCount; i++)
    {
        struct FieldObj *entry = obj->entries[i];
        OBJ_CALL(entry, createSprite, obj->idTable, obj->resList, obj->menu314);
    }
    for (i = 0; i < 8; i++)
        attached_sprite_obj_setup_sprite(obj->heapBufs[i]);
}
