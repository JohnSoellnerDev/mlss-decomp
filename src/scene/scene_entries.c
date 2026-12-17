/* Builds a scene object's entries from its object definition and block table. */

#include "global.h"
#include "structs.h"
#include "field/hit_block.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_script_init.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "scene/scene_entries.h"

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

extern u8 *gUnk_03000FC0;
extern const u8 gHeapTagItemKind0[];
extern const u8 gHeapTagItemKind1[];
extern const u8 gHeapTagItemKind2[];
extern const u8 gSceneObjKind3Tag[];
extern const u8 gSceneObjKind4Tag[];
extern const u8 gSceneObjKind5Tag[];
extern const u8 gSceneObjKind6Tag[];
extern const u8 gSceneObjKind7Tag[];
extern const u8 gSceneObjItemTag[];

// Creates the scene's entries from object definition `def`. Kind 0 are the bros (entries
// 0 and 1, each with its slot in slots20C); kinds 1-7 are allocated by kind, and since
// the definition lists each kind together, first<k>/count<k> record where each kind's
// run starts and how long it is. Then marks the leading bro (flags208 bit 2), notes the
// first entry of kinds 1-3 and their total, and allocates the 8 slot objects.
void build_scene_children(struct SceneObj *obj, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstTarget;
    struct SceneItem *entry;

    bank_byte1_high(def, &obj->entryCount);
    obj->first1 = 0;
    obj->count1 = 0;
    obj->first3 = 0;
    obj->count3 = 0;
    obj->first7 = 0;
    obj->count7 = 0;
    obj->first5 = 0;
    obj->count5 = 0;
    obj->first4 = 0;
    obj->count4 = 0;
    obj->first6 = 0;
    obj->count6 = 0;
    obj->first2 = 0;
    obj->count2 = 0;

    for (index = 0; index < obj->entryCount; index++)
    {
        kind = object_def_mode(def, index);
        switch (kind)
        {
        case 0:
            entry = (struct SceneItem *)obj_init_defaults(heap_alloc2(0x38C, 1, gHeapTagItemKind0, 1), def, index);
            if (obj->flagsFB & 4)
                obj_set_motion_params((struct FieldObj *)entry, 0x100, 0x100, 0xD2, 0xD);
            else
                obj_set_motion_params((struct FieldObj *)entry, 0x200, 0x200, 0x52C, 0x75);
            entry->ptr368 = (u32)&obj->slots20C[index];
            obj->entries[index] = entry;
            break;
        case 1:
            obj->entries[index] = (struct SceneItem *)obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind1, 1), def, index);
            if (obj->first1 == 0)
                obj->first1 = index;
            obj->count1++;
            break;
        case 2:
            obj->entries[index] = (struct SceneItem *)obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind2, 1), def, index);
            if (obj->first2 == 0)
                obj->first2 = index;
            obj->count2++;
            break;
        case 3:
            obj->entries[index] = (struct SceneItem *)obj_init_with_child(heap_alloc2(0x348, 1, gSceneObjKind3Tag, 1), def, index);
            if (obj->entries[index]->child != 0)
                obj->entries[index]->child->index54 = index;
            if (obj->first3 == 0)
                obj->first3 = index;
            obj->count3++;
            break;
        case 4:
            obj->entries[index] = (struct SceneItem *)obj_init(heap_alloc2(0x33C, 1, gSceneObjKind4Tag, 1), def, index);
            if (obj->first4 == 0)
                obj->first4 = index;
            obj->count4++;
            break;
        case 5:
            entry = (struct SceneItem *)obj_init(heap_alloc2(0x33C, 1, gSceneObjKind5Tag, 1), def, index);
            // Its story flag (0x1160 + id) set: start with these bits cleared.
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, entry->bits22C.id + 0x1160) == 1)
            {
                entry->bits20C.b0 = 0;
                entry->bits20F.b1 = 0;
            }
            entry->bits210.b5 = 1;
            obj->entries[index] = entry;
            if (obj->first5 == 0)
                obj->first5 = index;
            obj->count5++;
            break;
        case 6:
            obj->entries[index] = (struct SceneItem *)obj_init_flags(heap_alloc2(0x33C, 1, gSceneObjKind6Tag, 1), def, index);
            if (obj->first6 == 0)
                obj->first6 = index;
            obj->count6++;
            break;
        case 7:
            obj->entries[index] = (struct SceneItem *)obj_init_state(heap_alloc2(0x350, 1, gSceneObjKind7Tag, 1), def, index);
            if (obj->first7 == 0)
                obj->first7 = index;
            obj->count7++;
            break;
        default:
            obj->entries[index] = 0;
            break;
        }
        obj->entries[index]->bits210.b4 = obj->entries[index]->bits20C.b5;
        obj->entries[index]->mode239 = 0x10 >> ((struct Bits8 *)&obj->flagsFB)->b2;
        obj->entries[index]->index54 = index;
    }

    obj->entries[((struct Bits8 *)&obj->flags208)->b2]->bits352.b7 = 1;
    firstTarget = obj->first1;
    if (firstTarget == 0)
    {
        firstTarget = obj->first2;
        if (firstTarget == 0)
            firstTarget = obj->first3;
    }
    obj->hint11C = firstTarget;
    obj->sum11D = obj->count1 + obj->count2 + obj->count3;

    for (slot = 0; slot < 8; slot++)
        obj->slotsA8[slot] = (u32)set_low3_bits(heap_alloc2(0x4C, 1, gSceneObjItemTag, 1), slot);
}

extern const u8 gTagSblk[];
/*
 * Fills the object's entries from its block table: the header holds the block count, the first
 * block id and the offset back to the 8-byte block entries. Object blocks (type 0, 0x20 or 0x40,
 * with or without 0x10) each become a sub-object in entries[]; hit blocks (0xA0 and 0xC0, solid
 * unless 0xA0) go in hits[], blocked while their story flag (0x1360 + block id) is set.
 */
void build_object_table(struct Obj *obj)
{
    u8 *header;
    u8 *block;
    u16 blockId;
    s32 count;
    s32 i;
    u8 type;
    struct SceneItem *item;
    u32 tag;

    header = obj->blockTable;
    blockId = (header[2] << 8) | header[1];
    count = header[0];
    block = header - ((header[4] << 8) | header[3]);
    obj->entryCount = 0;
    for (i = 0; i < count; i++, blockId++, block += 8)
    {
        type = block[0];
        switch (type & ~0x10)
        {
        case 0:
        case 0x20:
        case 0x40:
            item = (struct SceneItem *)obj_init_from_entry(heap_alloc2(0x350, 1, gTagSblk, 1), block, blockId, -1, -1);
            if ((type & 0x10) && (item->flags33C & 1))
                item->bits20F.b1 = 0;
            item->index54 = obj->entryTotal;
            obj->entries[obj->entryTotal] = (struct Obj *)item;
            if (obj->cntF == 0)
                obj->cntF = obj->entryTotal;
            obj->cntG++;
            obj->entryTotal++;
            break;
        case 0xA0:
        case 0xC0:
            obj->hits[obj->entryCount].flags.solid = (type != 0xA0);
            obj->hits[obj->entryCount].flags.blocked = test_flag(gUnk_03000FC0 + 0x38C, 0, blockId + 0x1360);
            obj->hits[obj->entryCount].gx = block[1];
            obj->hits[obj->entryCount].gy = block[2];
            obj->hits[obj->entryCount].tag = tag = (block[3] & 0x7F) + ((((block[5] & 0x20) ? 0xFFFFFFE0 : 0) | (u8)(block[5] >> 1)) >> 3);
            obj->hits[obj->entryCount].blockId = blockId;
            obj->hits[obj->entryCount].def = block;
            obj->entryCount++;
            break;
        }
    }
}
