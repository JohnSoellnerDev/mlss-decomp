/* Sprite node list: copy of in-use nodes, sort, init and the object list pass. */

#include "global.h"
#include "gfx/sprite_parts.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"
#include "struct/block_rec.h"
#include "struct/record_source.h"

/* ObjListHead.palSlots: 16 slot words, OBJ_SLOT_FREE when unused, otherwise the owner's kind
   (bits 10-13) and id (bits 0-9). */
#define OBJ_SLOT_FREE 0xFFFF

/* One entry of the sprite node buffer (ObjListHead.buf3C, 130 of them): a doubly linked list kept
   sorted by key; iwram_routine_03006c53 copies out the nodes in use (unused == 0), 8 bytes apart. */
struct NodeRec
{
    u32 unk0;
    u16 unk4;
    u16 unused;
    u32 key;
    struct NodeRec *prev;
    struct NodeRec *next;
};

struct NodeListHead
{
    u8 filler0[0x10];
    struct NodeRec *first;
};

struct NodeCopy
{
    u32 unk0;
    u16 unk4;
};

extern struct BlockRec gSpriteBlockRecs;
extern const u8 gHeapTagSpriteNodes[];

/* ObjNode.unk10 read as a halfword: bits 1-5 a palette slot, bits 6-9 the count of slots used. */
struct ObjBits10
{
    u16 b0 : 1;
    u16 pal : 5;
    u16 palCount : 4;
    u16 rest : 6;
};

/* ObjNode.flags29: bit 3 set when the object shares another one's palette, bit 2 when it shares
 * another one's tile range (obj_list_pass_0a8c). */
struct Flags29Bits
{
    u8 lo2 : 2;
    u8 sharesRange : 1;
    u8 sharesPal : 1;
    u8 rest : 4;
};

/* ObjNode.unk1A as its two bytes. */
struct ObjId1A
{
    u8 lo;
    u8 hi;
};

/* Copies the in-use nodes (unused == 0) after head out to dst as 8-byte { u32, u16 } records, in list
   order. Returns the position just past the last copy. */
struct NodeCopy *iwram_routine_03006c53(struct NodeRec *head, struct NodeCopy *dst)
{
    struct NodeCopy *out = dst;

    while ((head = head->next) != NULL)
    {
        if (head->unused == 0)
        {
            u32 value = head->unk0;
            u16 flags = head->unk4;

            out->unk0 = value;
            out->unk4 = flags;
            out++;
        }
    }
    return out;
}

/* Insertion sort of the sprite node list by key, up to stop: each node is linked back in front of
   the nodes before it whose key is larger, so the list comes out in ascending key order. */
void sort_node_list(struct NodeListHead *list, struct NodeRec *stop)
{
    struct NodeRec *node = list->first;
    struct NodeRec *left;
    struct NodeRec *lastMoved;
    struct NodeRec *before;
    struct NodeRec *after;

    do
    {
        left = node->prev;
        lastMoved = NULL;
        while (left->key > node->key)
        {
            before = left->prev;
            after = node->next;
            before->next = node;
            after->prev = left;
            node->prev = before;
            left->prev = node;
            left->next = after;
            node->next = left;
            lastMoved = left;
            left = node->prev;
        }
        if (lastMoved != NULL)
            node = lastMoved->next;
        else
            node = node->next;
    } while (node != stop);
}

/* Sets the key of the first of `nodeCount` sprite nodes to 0 and marks the rest as unused. */
void init_node_flags(struct NodeRec *first, s32 nodeCount)
{
    s32 remaining;

    nodeCount--;
    remaining = nodeCount;
    first->key = 0;
    first++;
    while (remaining != 0)
    {
        first->unused = 1;
        remaining--;
        first++;
    }
}

/* Links `count` nodes of a buffer into a doubly linked list, each marked unused with key -1. */
void init_node_list(struct NodeRec *node, u32 count)
{
    struct NodeRec *prev = NULL;
    struct NodeRec *next;

    while (count != 0)
    {
        node->unused = 1;
        node->key = -1;
        node->prev = prev;
        next = node + 1;
        node->next = next;
        prev = node;
        count--;
        /* never true: keeps `node++` a plain increment so the unrolled loop matches */
        if (prev != node)
            next = NULL;
        node++;
    }
    (node - 1)->next = NULL;
}

/* gSpriteCmdHandlers holds this many sprite-command handlers. */
#define SPRITE_CMD_HANDLER_COUNT 6
#define THUMB_BIT 1 /* set in the address of a Thumb routine */

/* Writes the four-word record at src->rec: a type word of 1, the two source values (unk50, then unk4C) and a zero word. */
void fill_record_08f4(struct RecordSource *src)
{
    u32 *rec = src->rec;

    rec[0] = 1;
    rec[1] = src->unk50;
    rec[2] = src->unk4C;
    rec[3] = 0;
}

/* Frees the routines copied into RAM for drawing objects: the object-list routine block
 * (gSpriteSortRoutine, with its entry points gSpriteEmitRoutine / gSpriteThirdRoutine) and every loaded
 * sprite-command handler (gSpriteCmdHandlers[i] where bit i of gSpriteHandlerMask is set, its Thumb bit
 * removed to get the block back), then marks them all unloaded. */
void release_timers_0908(void)
{
    s32 i;
    u32 *handler;

    heap_free((void *)gSpriteSortRoutine);
    gSpriteSortRoutine = 0;
    gSpriteEmitRoutine = 0;
    gSpriteThirdRoutine = 0;
    for (i = 0; i < SPRITE_CMD_HANDLER_COUNT; i++)
    {
        if ((gSpriteHandlerMask >> i) & 1)
        {
            handler = &gSpriteCmdHandlers[i];
            *handler = *handler - THUMB_BIT;
            heap_free((void *)*handler);
            *handler = 0;
        }
    }
    gSpriteHandlerMask = 0;
}

/* Stores v into a byte start value and into the cursor that begins at it. */
#define SET_BYTE_PAIR(start, cursor, v) do { (start) = (v); (cursor) = (v); } while (0)

/* Sets up the object list and the heap: gModelCtx points at the list head, the heap's first block
   record becomes one free block covering EWRAM up to the list, the head is cleared and gets its
   tile range end (a0), slot start (a1) and palette start (a2), all 16 slots are marked free, and
   a 0xA28-byte node buffer is allocated (from heap pool 0 when bit 7 of a3 is set, else pool 1)
   and filled with 0x82 free nodes after the sprite buffers are set up from a3. */
void init_obj_09a8(u16 a0, u8 a1, u8 a2, u8 a3)
{
    struct ObjListHead *obj = &gObjLists;
    struct BlockRec *aux = &gSpriteBlockRecs;
    s32 i;

    gModelCtx = obj;
    aux->next = NULL;
    aux->prev = NULL;
    aux->size = 0x0003FFB8;
    aux->kind = 0;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, 0x40);
    obj->rangeEnd = obj->unk0A = a0;
    SET_BYTE_PAIR(obj->unk04, obj->unk03, a1);
    SET_BYTE_PAIR(obj->unk06, obj->unk05, a2);
    obj->firstBlock = aux;
    for (i = 0; i < 16; i++)
        obj->palSlots[i] |= OBJ_SLOT_FREE;
    obj->buf3C = heap_alloc(0xA28, ((u32)a3 >> 7) ^ 1, gHeapTagSpriteNodes, 0);
    setup_sprite_buffers(a3);
    init_node_list(obj->buf3C, 0x82);
}

/* One pass over the list's objects that have flag 0x40: each gets a palette and a tile range, shared
   with an earlier identical object when the list's mode says so (bit 2 for palettes, bit 1 for ranges),
   else the next free palette and range; then the object's graphics are stepped into the OAM. */
void obj_list_pass_0a8c(void)
{
    struct ObjListHead *list = &gObjLists;
    struct Sprite *obj = list->first;
    struct Sprite *earlier;
    u16 rangeNext;
    u8 palNext;
    u32 oamPos;
    s32 palShared;
    s32 rangeShared;

    list->oamUsed = 0;
    gSpriteThirdRoutine(list->buf3C, 0x82);
    if (obj != NULL)
    {
        rangeNext = list->rangeEnd;
        palNext = list->unk06;
        oamPos = *(u32 *)((u8 *)list->buf3C + 0x10);
        do
        {
            if (obj->flags29 & 0x40)
            {
                if (list->mode & 2)
                {
                    palShared = 0;
                    earlier = list->first;
                    while (earlier != obj)
                    {
                        if (!(earlier->flags.byte & 0x20)
                            && (earlier->b1E & 0xF) == (obj->b1E & 0xF)
                            && ((struct ObjId1A *)&earlier->unk1A)->lo == ((struct ObjId1A *)&obj->unk1A)->lo
                            && ((struct ObjId1A *)&earlier->unk1A)->hi == ((struct ObjId1A *)&obj->unk1A)->hi
                            && earlier->unk22 == obj->unk22
                            && *(u32 *)&earlier->unk04 == *(u32 *)&obj->unk04
                            && *(u32 *)&earlier->unk08 == *(u32 *)&obj->unk08
                            && earlier->rotation == obj->rotation
                            && (earlier->mirror.byte & 0xC0) == (obj->mirror.byte & 0xC0))
                        {
                            palShared = 1;
                            break;
                        }
                        earlier = earlier->next;
                        if (earlier == NULL)
                            break;
                    }
                    if (palShared)
                    {
                        ((struct ObjBits10 *)&obj->unk10)->pal = (earlier->unk10.byte & 0x3E) >> 1;
                        ((struct Flags29Bits *)&obj->flags29)->sharesPal = 1;
                    }
                    else
                    {
                        ((struct ObjBits10 *)&obj->unk10)->pal = palNext;
                        ((struct Flags29Bits *)&obj->flags29)->sharesPal = 0;
                    }
                }
                else
                {
                    ((struct ObjBits10 *)&obj->unk10)->pal = palNext;
                    ((struct Flags29Bits *)&obj->flags29)->sharesPal = 0;
                }
                rangeShared = 0;
                if (obj->block44 != 0)
                {
                    if (list->mode & 1)
                    {
                        earlier = list->first;
                        while (earlier != obj)
                        {
                            if (*(u32 *)earlier->block48 == 0 && !(earlier->flags.byte & 0x20)
                                && (earlier->b1E & 0xF) == (obj->b1E & 0xF)
                                && earlier->unk18 == obj->unk18
                                && earlier->unk1A == obj->unk1A
                                && earlier->unk22 == obj->unk22)
                            {
                                rangeShared = 1;
                                break;
                            }
                            earlier = earlier->next;
                            if (earlier == NULL)
                                break;
                        }
                        if (rangeShared)
                        {
                            obj->rangeStart = earlier->rangeStart;
                            ((struct Flags29Bits *)&obj->flags29)->sharesRange = 1;
                        }
                        else
                        {
                            obj->rangeStart = rangeNext;
                            ((struct Flags29Bits *)&obj->flags29)->sharesRange = 0;
                        }
                    }
                    else
                    {
                        obj->rangeStart = rangeNext;
                        ((struct Flags29Bits *)&obj->flags29)->sharesRange = 0;
                    }
                }
                oamPos = obj_gfx_step((struct GfxSprite *)obj, oamPos, (u32)(&list->oamUsed));
                palNext += ((u32)*(u16 *)&obj->unk10 << 22) >> 28;
                if (obj->block44 != 0 && !rangeShared)
                    rangeNext += obj->rangeLen;
            }
            obj = obj->next;
        } while (obj != NULL);
        list->oamCur = (struct OamNode *)oamPos;
    }
}
