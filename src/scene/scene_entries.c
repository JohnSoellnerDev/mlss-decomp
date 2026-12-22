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
#include "globals.h"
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
// run starts and how long it is. Then marks the leading bro (leader), notes the
// first entry of kinds 1-3 and their total, and allocates the 8 slot objects.
void build_scene_children(struct Room *obj, u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstTarget;
    struct FieldObj *entry;

    bank_byte1_high(def, &obj->entryCount);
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
        kind = object_def_mode(def, index);
        switch (kind)
        {
        case 0:
            entry = obj_init_defaults(heap_alloc2(0x38C, 1, gHeapTagItemKind0, 1), def, index);
            if (obj->underwater)
                obj_set_motion_params(entry, 0x100, 0x100, 0xD2, 0xD);
            else
                obj_set_motion_params(entry, 0x200, 0x200, 0x52C, 0x75);
            entry->u.bro.slot = &obj->slots[index];
            obj->entries[index] = entry;
            break;
        case 1:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind1, 1), def, index);
            if (obj->charStart == 0)
                obj->charStart = index;
            obj->charCount++;
            break;
        case 2:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gHeapTagItemKind2, 1), def, index);
            if (obj->boardStart == 0)
                obj->boardStart = index;
            obj->boardCount++;
            break;
        case 3:
            obj->entries[index] =
                obj_init_with_child(heap_alloc2(0x348, 1, gSceneObjKind3Tag, 1), def, index);
            if (obj->entries[index]->u.enemy.body != NULL)
                obj->entries[index]->u.enemy.body->index = index;
            if (obj->enemyStart == 0)
                obj->enemyStart = index;
            obj->enemyCount++;
            break;
        case 4:
            obj->entries[index] = obj_init(heap_alloc2(0x33C, 1, gSceneObjKind4Tag, 1), def, index);
            if (obj->barrelStart == 0)
                obj->barrelStart = index;
            obj->barrelCount++;
            break;
        case 5:
            entry = obj_init(heap_alloc2(0x33C, 1, gSceneObjKind5Tag, 1), def, index);
            // Its story flag (0x1160 + id) set: start with these bits cleared.
            if (test_flag(gSaveData->roomFlags, NULL, entry->defWord1.bits.flagId + 0x1160) == 1)
            {
                entry->active = 0;
                entry->visible = 0;
            }
            entry->unk210_5 = 1;
            obj->entries[index] = entry;
            if (obj->rockStart == 0)
                obj->rockStart = index;
            obj->rockCount++;
            break;
        case 6:
            obj->entries[index] =
                (struct FieldObj *)obj_init_flags(heap_alloc2(0x33C, 1, gSceneObjKind6Tag, 1), def, index);
            if (obj->screenStart == 0)
                obj->screenStart = index;
            obj->screenCount++;
            break;
        case 7:
            obj->entries[index] = obj_init_state(heap_alloc2(0x350, 1, gSceneObjKind7Tag, 1), def, index);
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
    firstTarget = obj->charStart;
    if (firstTarget == 0)
    {
        firstTarget = obj->boardStart;
        if (firstTarget == 0)
            firstTarget = obj->enemyStart;
    }
    obj->walkerStart = firstTarget;
    obj->walkerCount = obj->charCount + obj->boardCount + obj->enemyCount;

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
            item = obj_init_from_entry(heap_alloc2(0x350, 1, gTagSblk, 1), block, blockId, -1, -1);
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
            ((struct HitFlagsView *)room)->hits[room->hitCount].flags.solid = (type != 0xA0);
            ((struct HitFlagsView *)room)->hits[room->hitCount].flags.blocked =
                test_flag(gSaveData->roomFlags, NULL, blockId + 0x1360);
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
