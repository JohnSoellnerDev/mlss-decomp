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
#include "struct/ent_desc.h"
#include "struct/ent_desc1.h"
#include "struct/ent_desc3.h"
#include "struct/ent_desc10.h"
#include "struct/ent_class.h"
#include "struct/scene_entry_id_word.h"
#include "globals.h"
#include "struct/sub_obj.h"
#include "struct/room.h"
#include "struct/field_obj.h"

/* HitEntry.flags as bits, at its Room.hits offset (0x134) until hit_entry.h gains a bitfield union. */
struct HitFlagsBits
{
    u8 solid : 1;   /* not an 0xA0 block: hit even when desc->unk54 != 1 */
    u8 blocked : 1; /* its story flag (0x1360 + blockId) is set */
    u8 rest : 6;
} __attribute__((packed));

struct HitFlagsView
{
    u8 filler0[0x134];

    struct
    {
        struct HitFlagsBits flags;
        u8 filler1[0xC - 1];
    } hits[16];
};

// Finds or allocates OBJ palette slots for palette `palId` (bank in its top nibble, else `bank`)
// and copies it into the palette buffer unless `noCopy`; `slot` -1 takes any free slot.
// Writes the mask of the slots used to *slotMask.

typedef void (*EntCb)(void *view, void *sel, u32 a, u32 b);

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
void build_scene_children(struct Room *obj, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstTarget;
    struct FieldObj *entry;

    bank_byte1_high(def, &obj->entryCount);
    obj->first1 = 0;
    obj->count1 = 0;
    obj->modeStart = 0;
    obj->modeCount = 0;
    obj->animStart = 0;
    obj->animCount = 0;
    obj->listB2Start = 0;
    obj->listB2Count = 0;
    obj->listB1Start = 0;
    obj->listB1Count = 0;
    obj->first6 = 0;
    obj->count6 = 0;
    obj->listAStart = 0;
    obj->listACount = 0;

    for (index = 0; index < obj->entryCount; index++)
    {
        kind = object_def_mode(def, index);
        switch (kind)
        {
        case 0:
            entry =
                (struct FieldObj *)obj_init_defaults(heap_alloc2(0x38C, 1, gHeapTagItemKind0, 1), def, index);
            if (obj->flagsFB & 4)
                obj_set_motion_params((struct FieldObj *)entry, 0x100, 0x100, 0xD2, 0xD);
            else
                obj_set_motion_params((struct FieldObj *)entry, 0x200, 0x200, 0x52C, 0x75);
            entry->u.bro.slot = (struct BroSlot *)(u32)&obj->slots[index];
            obj->entries[index] = entry;
            break;
        case 1:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind1, 1), def, index);
            if (obj->first1 == 0)
                obj->first1 = index;
            obj->count1++;
            break;
        case 2:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind2, 1), def, index);
            if (obj->listAStart == 0)
                obj->listAStart = index;
            obj->listACount++;
            break;
        case 3:
            obj->entries[index] =
                obj_init_with_child(heap_alloc2(0x348, 1, gSceneObjKind3Tag, 1), def, index);
            if (((struct FieldObj *)obj->entries[index])->u.enemy.body != NULL)
                ((struct FieldObj *)obj->entries[index])->u.enemy.body->index = index;
            if (obj->modeStart == 0)
                obj->modeStart = index;
            obj->modeCount++;
            break;
        case 4:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gSceneObjKind4Tag, 1), def, index);
            if (obj->listB1Start == 0)
                obj->listB1Start = index;
            obj->listB1Count++;
            break;
        case 5:
            entry = (struct FieldObj *)obj_init(heap_alloc2(0x33C, 1, gSceneObjKind5Tag, 1), def, index);
            // Its story flag (0x1160 + id) set: start with these bits cleared.
            if (test_flag(gSaveData + 0x38C, NULL, entry->defWord1.bits.flagId + 0x1160) == 1)
            {
                entry->flags.bits.active = 0;
                entry->flags.bits.visible = 0;
            }
            entry->flags.bits.unk210_5 = 1;
            obj->entries[index] = entry;
            if (obj->listB2Start == 0)
                obj->listB2Start = index;
            obj->listB2Count++;
            break;
        case 6:
            obj->entries[index] =
                (struct FieldObj *)obj_init_flags(heap_alloc2(0x33C, 1, gSceneObjKind6Tag, 1), def, index);
            if (obj->first6 == 0)
                obj->first6 = index;
            obj->count6++;
            break;
        case 7:
            obj->entries[index] =
                (struct FieldObj *)obj_init_state(heap_alloc2(0x350, 1, gSceneObjKind7Tag, 1), def, index);
            if (obj->animStart == 0)
                obj->animStart = index;
            obj->animCount++;
            break;
        default:
            obj->entries[index] = NULL;
            break;
        }
        ((struct FieldObj *)obj->entries[index])->flags.bits.savedSolidToBros =
            ((struct FieldObj *)obj->entries[index])->flags.bits.solidToBros;
        ((struct FieldObj *)obj->entries[index])->animSpeed = 0x10 >> ((struct Bits8 *)&obj->flagsFB)->b2;
        ((struct FieldObj *)obj->entries[index])->index = index;
    }

    ((struct FieldObj *)obj->entries[((struct Bits8 *)&obj->flags208)->b2])->u.bro.touch.bits.unk352_7 = 1;
    firstTarget = obj->first1;
    if (firstTarget == 0)
    {
        firstTarget = obj->listAStart;
        if (firstTarget == 0)
            firstTarget = obj->modeStart;
    }
    obj->motionStart = firstTarget;
    obj->motionCount = obj->count1 + obj->listACount + obj->modeCount;

    for (slot = 0; slot < 8; slot++)
        obj->heapBufs[slot] = set_low3_bits(heap_alloc2(0x4C, 1, gSceneObjItemTag, 1), slot);
}

extern const u8 gTagSblk[];

/*
 * Fills the object's entries from its block table: the header holds the block count, the first
 * block id and the offset back to the 8-byte block entries. Object blocks (type 0, 0x20 or 0x40,
 * with or without 0x10) each become a sub-object in entries[]; hit blocks (0xA0 and 0xC0, solid
 * unless 0xA0) go in hits[], blocked while their story flag (0x1360 + block id) is set.
 */
void build_object_table(struct Room *room)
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
    room->hitCount = 0;
    for (i = 0; i < count; i++, blockId++, block += 8)
    {
        type = block[0];
        switch (type & ~0x10)
        {
        case 0:
        case 0x20:
        case 0x40:
            item = (struct FieldObj *)obj_init_from_entry(heap_alloc2(0x350, 1, gTagSblk, 1), block, blockId,
                                                          -1, -1);
            if ((type & 0x10) && (item->u.bro.contact.byte & 1))
                item->flags.bits.visible = 0;
            item->index = room->entryCount;
            room->entries[room->entryCount] = item;
            if (room->animStart == 0)
                room->animStart = room->entryCount;
            room->animCount++;
            room->entryCount++;
            break;
        case 0xA0:
        case 0xC0:
            ((struct HitFlagsView *)room)->hits[room->hitCount].flags.solid = (type != 0xA0);
            ((struct HitFlagsView *)room)->hits[room->hitCount].flags.blocked =
                test_flag(gSaveData + 0x38C, NULL, blockId + 0x1360);
            room->hits[room->hitCount].tileX = block[1];
            room->hits[room->hitCount].tileY = block[2];
            room->hits[room->hitCount].tileZ = tag =
                (block[3] & 0x7F) + ((((block[5] & 0x20) ? 0xFFFFFFE0 : 0) | (block[5] >> 1)) >> 3);
            room->hits[room->hitCount].half4 = blockId;
            room->hits[room->hitCount].data = block;
            room->hitCount++;
            break;
        }
    }
}
