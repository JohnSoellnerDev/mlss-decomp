/* Scene object sprites: sprite entries, hit lookup, description entries, the item message,
 * palettes and sprite setup. */

#include "global.h"
#include "structs.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "effect/effect_state.h"
#include "scene/scene_sprites.h"

struct SubObj
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
    s32 z;
    s32 h;
    u8 filler1C[0x24 - 0x1C];
    u8 dir : 3;
    u8 rest24 : 5;
    u8 filler25[0x368 - 0x25];
    u8 *table;
};

struct Obj
{
    u8 filler0[0xC];
    s32 posX;
    s32 posY;
    s32 depth;
    s32 depthDelta;
    u8 *unk1C;
    u8 filler20[0x28 - 0x20];
    struct Obj *entries[2];
    u8 filler30[0x40 - 0x30];
    s32 deltaDir;
    u8 filler44[0xCC - 0x44];
    u8 *resList;
    u8 *record;
    u8 filler0D4[0xDC - 0xD4];
    u8 *blockTable; /* count, first block id (u16), offset back to its 8-byte entries (u16) */
    u8 filler0E0[0xF8 - 0xE0];
    u32 lo6F8 : 6;
    u32 bitF8_6 : 1;
    u32 bitF8_7 : 1;
    u8 fillerF9;
    u32 lo5FA : 5;
    u32 mid5FA : 5;
    u32 hi6FA : 6;
    u8 unkFC;
    u8 filler0FD[0x10A - 0xFD];
    u8 unk10A;
    u8 entryTotal;
    u8 filler10C;
    u8 resCount;
    u8 cntA;
    u8 filler10F;
    u8 cntB;
    u8 filler111;
    u8 cntC;
    u8 filler113;
    u8 cntD;
    u8 filler115;
    u8 cntE;
    u8 filler117[0x11A - 0x117];
    u8 cntF;
    u8 cntG;
    u8 filler11C[0x124 - 0x11C];
    u16 room;
    u8 filler126[0x12A - 0x126];
    u8 testLevel;
    u8 filler12B[0x134 - 0x12B];
    /* the map's hit blocks (build_object_table) */
    struct HitEntry
    {
        struct
        {
            u8 solid : 1;   /* not an 0xA0 block: hit even when desc->unk54 != 1 */
            u8 blocked : 1; /* its story flag (0x1360 + blockId) is set */
            u8 rest : 6;
        } __attribute__((packed)) flags;
        u8 gx;
        u8 gy;
        u8 tag;
        u16 blockId;
        u8 filler6[2];
        u8 *def; /* its 8-byte block entry */
    } hits[16];
    u8 entryCount;
    u8 filler1F5;
    u16 seqTimer;
    s8 seqIndex;
    u8 filler1F9[0x200 - 0x1F9];
    struct SubObj *sub200;
    struct SubObj *sub204;
    u32 bit208_0 : 1;
    u32 bit208_1 : 1;
    u32 bit208_2 : 1; /* which bro leads */
    u32 bit208_3 : 1;
    u32 bit208_4 : 1;
    u32 bit208_5 : 1;
    u32 bit208_6 : 1;
    u32 bit208_7 : 1;
    u8 filler209[0x246 - 0x209];
    u8 unk246;
    u8 filler247[0x26B - 0x247];
    u8 unk26B;
    u8 filler26C[0x270 - 0x26C];
    s16 boxYOfs;
    u16 boxXSize;
    u16 boxDepthSize;
    u16 boxYSize;
    u8 filler278[0x2D8 - 0x278];
    u8 partnerLo5 : 5; /* 0x1F: the partner is with the leader (obj_fill_sprite_entry) */
    u8 partnerDir : 3;
    u8 filler2D9;
    u16 unk2DA;
    s32 unk2DC;
    s32 unk2E0;
    s32 unk2E4;
    s32 unk2E8;
    u8 filler2EC[0x31C - 0x2EC];
    u32 unk31C;
};

struct SysRam
{
    u8 filler0[0x28];
    u16 keys28;
    u16 pressed;
    u8 filler2C[0x8C0 - 0x2C];
    u8 lang8C0;
};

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

extern struct SysRam gSys;
// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.

typedef void (*EntCb)(void *view, void *sel, u32 a, u32 b);

struct EntDesc
{
    s16 viewOff;
    u16 filler2;
    EntCb cb;
};

struct EntDesc1
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view);
};

struct EntDesc3
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view, void *entries, u32 a);
};

struct EntDesc10
{
    s16 viewOff;
    u16 filler2;
    void (*cb)(void *view, u32 a, u32 b, void *c);
};

struct EntClass
{
    u8 filler0[0x10];
    struct EntDesc10 desc10;
    u8 filler18[0x60 - 0x18];
    struct EntDesc desc;
    struct EntDesc1 desc68;
    struct EntDesc3 desc70;
};


struct Word22C
{
    u32 lo : 10;
    u32 id : 12;
    u32 hi : 10;
};

struct SceneItem
{
    u8 filler0[0x54];
    u8 index54;
    u8 filler55[0x20C - 0x55];
    struct Bits8 bits20C;
    u8 filler20D[0x20F - 0x20D];
    struct Bits8 bits20F;
    struct Bits8 bits210;
    u8 filler211[0x22C - 0x211];
    struct Word22C bits22C;
    u8 filler230[0x239 - 0x230];
    u8 mode239;
    u8 filler23A[0x338 - 0x23A];
    struct EntClass *info;
    u8 flags33C;
    u8 filler33D[0x344 - 0x33D];
    struct SceneItem *child;
    u8 filler348[0x352 - 0x348];
    struct Bits8 bits352;
    u8 filler353[0x368 - 0x353];
    u32 ptr368;
};

struct SceneSlot
{
    u8 data[0x18];
};

struct SceneObj
{
    u8 filler0[0x1C];
    u8 *unk1C;
    u8 filler20[0x28 - 0x20];
    struct SceneItem *entries[0x20];
    u32 slotsA8[8];
    u32 unkC8;
    u32 unkCC;
    u8 filler0D0[0xFB - 0xD0];
    u8 flagsFB;
    u8 filler0FC[0x10B - 0xFC];
    u8 entryCount;
    u8 filler10C[0x10E - 0x10C];
    u8 first1;
    u8 count1;
    u8 first2;
    u8 count2;
    u8 first3;
    u8 count3;
    u8 first4;
    u8 count4;
    u8 first5;
    u8 count5;
    u8 first6;
    u8 count6;
    u8 first7;
    u8 count7;
    u8 hint11C;
    u8 sum11D;
    u8 filler11E[0x208 - 0x11E];
    u8 flags208;
    u8 filler209[0x20C - 0x209];
    struct SceneSlot slots20C[2];
    u8 filler23C[0x314 - 0x23C];
    void *child314;
};

extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern u16 gUnk_03000D3C;
void obj_fill_sprite_entry(struct Obj *obj)
{
    u8 *base = (u8 *)gUnk_03000FFC + (((gUnk_03000D40 << 0x1C) >> 0x1E) * 0x6F8 + 0x10);
    struct SaveField *field = (struct SaveField *)(base + 4);
    struct SaveBro *lead;
    struct SaveBro *partner;

    field->bitF8 = obj->bitF8_6;
    field->bit208_0 = obj->bit208_0;
    field->bit208_1 = obj->bit208_1;
    field->bit208_2 = obj->bit208_2;
    field->bit208_3 = obj->bit208_3;
    field->bit208_4 = obj->bit208_4;
    field->hi26B = obj->unk26B >> 5;
    field->mid246 = (obj->unk246 & 0x1C) >> 2;
    field->midFA = obj->mid5FA;
    field->bit208_6 = obj->bit208_6;
    field->bit208_7 = obj->bit208_7;
    field->keys = gUnk_03000D3C;

    lead = &field->bros[obj->bit208_2];
    lead->room = obj->room;
    lead->dir = obj->sub200->dir;
    lead->x = obj->sub200->x / 0x100;
    lead->y = obj->sub200->y / 0x100;
    lead->z = obj->sub200->z / 0x100;
    lead->h = obj->sub200->h / 0x100;

    partner = &field->bros[obj->bit208_2 ^ 1];
    if (obj->partnerLo5 == 0x1F)
    {
        partner->room = obj->room;
        partner->dir = obj->sub204->dir;
        partner->x = obj->sub204->x / 0x100;
        partner->y = obj->sub204->y / 0x100;
        partner->z = obj->sub204->z / 0x100;
        partner->h = obj->sub204->h / 0x100;
    }
    else
    {
        s32 dir;

        partner->room = obj->unk2DA;
        dir = obj->partnerDir;
        ((s8 *)partner)[2] = (((s8 *)partner)[2] & ~7) | dir;
        partner->x = obj->unk2DC / 0x100;
        partner->y = obj->unk2E0 / 0x100;
        partner->z = obj->unk2E4 / 0x100;
        partner->h = obj->unk2E8 / 0x100;
    }
}

/*
 * Looks for the map hit block that the descriptor's point (posX, posY, in pixels) is on, among the object's hit
 * entries. Entries marked blocked are skipped, and so are non-solid entries unless desc->unk54 is 1. A point
 * inside the block's inner box returns its index; a point in the margin around it (8 pixels further out) returns
 * the index with 0x80 set. Returns -1 when no block is hit.
 */
u32 obj_find_hit_entry(struct Obj *obj, struct Desc *desc)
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

    if (obj->entryCount != 0)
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
        for (i = 0; i < obj->entryCount; e++, i++)
        {
            if (e->flags.blocked)
                continue;
            if (desc->unk18 != 0)
                continue;
            if (tag != e->tag)
                continue;
            if (desc->unk54 != 1 && !e->flags.solid)
                continue;
            left = e->gx << 4;
            right = left + 0xF;
            top = e->gy << 4;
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

struct DescRecord
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
    u8 filler20[0x23 - 0x20];
    u8 order23;
};

struct DescFlags12
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct DescFlags1F
{
    u8 mode : 2;
    u8 rest : 6;
};

struct DescSlot
{
    struct DescRecord *rec;
    s16 x;
    s16 y;
};

struct DescHolder
{
    u8 filler0[0x25C];
    struct DescSlot slots[4];
};

// u8 stack argument the original passes unpromoted (ldrb on the stack slot)
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

extern u8 gSlotByCount[];

/* Shows a description entry for `count` (1-4) of obj: uses the holder slot whose record has flags12 bit 5 set,
 * or else the one with the highest draw order (order23). It loads record count - 1 into that slot, places it at
 * (x, y - z - h) in 1/256 units, and plays the entry's sound when flagArg is set. */
void obj_draw_desc_entries(struct Obj *obj, s32 x, s32 y, s32 z, s32 h, s32 count, ByteArg unused, ByteArg flagArg)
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
        if (((struct DescHolder *)obj->unk1C)->slots[i].rec->flags12 & 0x20)
        {
            slot = &((struct DescHolder *)obj->unk1C)->slots[i];
            break;
        }
    }
    if (slot == NULL)
    {
        bestOrder = -1;
        for (i = 0; i < 4; i++)
        {
            if (((struct DescHolder *)obj->unk1C)->slots[i].rec->order23 > bestOrder)
            {
                slot = &((struct DescHolder *)obj->unk1C)->slots[i];
                bestOrder = ((struct DescHolder *)obj->unk1C)->slots[i].rec->order23;
            }
        }
    }
    x /= 256;
    y = (y - z - h) / 256;
    obj_load_record((struct RecObj *)slot->rec, recordId, 0, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)slot->rec);
    ((struct DescFlags12 *)&slot->rec->flags12)->mode = 2;
    slot->rec->unkE = 0x800 - y;
    ((struct DescFlags1F *)&slot->rec->flags1F)->mode = 1;
    slot->x = x;
    slot->y = y;
    if (playSound)
        set_slot_value(gSlotByCount[count], -1);
}

extern u8 gItemTable[];
extern u8 gStringTable12[];
extern u8 *gPrefixPtr;

struct FcBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

// Writes the "got an item" message for a block's drop into the text buffer (obj->unk1C + 0x27C):
// the prefix string, then the drop's name in the current language (kinds 4-11: the item's name
// from gItemTable; kinds 12 and up: an entry of gStringTable12; kinds 0-3 have no message), then
// the control codes FF 0C 1E FF 0A. The name's first string is skipped; its second is copied.
// Sets unkFC bit 1 to flag and starts the message timer (unk10A) at 20.
void obj_build_message(struct Obj *obj, u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = 0;
    u8 *entry;
    u32 offset;
    u32 table;
    u8 *dst;
    u8 *prefix;
    u8 ch;

    if ((u32)(kind - 4) <= 7)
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
        u32 lang = gSys.lang8C0;
        u32 *names = *(u32 **)entry;
        name = *(u8 **)names[lang];
    }
check:
    if (name != 0)
    {
        refresh_bg_layer(obj->unk31C);
        dst = obj->unk1C + 0x27C;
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
        ((struct FcBits *)&obj->unkFC)->b1 = flag;
        obj->unk10A = 0x14;
    }
}

// Loads the object's palettes into OBJ palette slots: every palette id in the bank's list
// (any free slot), then a variant palette for unk246 kinds 0x10 and 4 into slot 12, and the
// shared palettes 0x8003, 0x8000 and 0x8001 into slots 13-15.
void obj_load_resources(struct Obj *obj, u16 id)
{
    u32 slotMask;
    u8 *palId;
    s32 i;
    u32 kind;

    palId = obj->resList = bank_data_5bit(id, &obj->resCount);
    for (i = 0; i < obj->resCount; i++, palId += 2)
    {
        find_or_alloc_obj_slots(0, *(u16 *)palId, 0, 0, 0, &slotMask, -1);
    }
    kind = obj->unk246 & 0x1C;
    if (kind == 0x10)
    {
        find_or_alloc_obj_slots(0, 0x1003, 0, 0, 0, &slotMask, 0xC);
    }
    else if (kind == 4)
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
void sprites_obj_setup_sprites(struct SceneObj *obj, u16 def)
{
    void *sprite;
    s32 i;

    for (i = 0; i < 4; i++)
    {
        sprite = create_obj_de4(0, 0x8009, 1, -1, -1, -1, -1);
        *(void **)(obj->unk1C + 0x25C + i * 8) = sprite;
        obj_load_record(sprite, 0, -1, 0, 0);
    }

    {
        struct SceneItem *active = obj->entries[((struct Bits8 *)&obj->flags208)->b2];
        struct EntDesc10 *desc = &active->info->desc10;
        desc->cb((u8 *)active + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
    }
    {
        u32 other = ((struct Bits8 *)&obj->flags208)->b2;
        struct SceneItem *e;

        other ^= 1;
        e = obj->entries[other];
        if (e != 0)
        {
            struct EntDesc10 *desc = &e->info->desc10;
            desc->cb((u8 *)e + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
        }
    }
    for (i = 2; i < obj->entryCount; i++)
    {
        struct SceneItem *entry = obj->entries[i];
        struct EntDesc10 *desc = &entry->info->desc10;
        desc->cb((u8 *)entry + desc->viewOff, obj->unkC8, obj->unkCC, obj->child314);
    }
    for (i = 0; i < 8; i++)
        attached_sprite_obj_setup_sprite((struct TileObj *)obj->slotsA8[i]);
}
