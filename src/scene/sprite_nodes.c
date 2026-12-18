/* Sprite node list: copy of in-use nodes, sort, init and the object list pass. */

#include "global.h"
#include "gfx/sprite_parts.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "globals.h"

struct ObjNode
{
    u32 unk00;
    u32 unk04;
    u32 unk08;
    s16 unk0C;
    u16 unk0E;
    u8 unk10;
    u8 unk11;
    u8 flags;
    u8 flags13;
    u16 slotMask;
    u16 unk16;
    u16 unk18;
    u16 unk1A;
    u16 unk1C;
    u8 unk1E;
    u8 filler1F[0x22 - 0x1F];
    u8 unk22;
    u8 filler23[0x29 - 0x23];
    u8 flags29;
    u8 filler2A[0x2E - 0x2A];
    u16 rangeStart;
    u16 rangeLen;
    u8 filler32[0x38 - 0x32];
    void *unk38;
    u8 filler3C[0x44 - 0x3C];
    u32 block44;
    u32 block48;
    u32 block4C;
    u32 block50;
    s32 unk54;
    s32 unk58;
    u8 filler5C[0x64 - 0x5C];
    struct ObjNode *prev;
    struct ObjNode *next;
};

struct ObjListHead
{
    u8 mode;
    u8 count;
    u8 unk02;
    u8 unk03;
    u8 unk04;
    u8 unk05;
    u8 unk06;
    u8 filler07;
    u16 rangeEnd;
    u16 unk0A;
    u16 slots0C[(0x2C - 0x0C) / 2];
    struct BlockRec *firstBlock;
    struct ObjNode *first;
    struct ObjNode *last;
    u32 unk38;
    void *buf3C;
};

/* ObjListHead.slots0C: 16 slot words, OBJ_SLOT_FREE when unused, otherwise the owner's kind
   (bits 10-13) and id (bits 0-9). */
#define OBJ_SLOT_FREE 0xFFFF

/* Header in front of every block of the heap; the block's payload starts 0x10 bytes in. */
struct BlockRec
{
    struct BlockRec *prev; /* previous block in address order */
    struct BlockRec *next; /* next block in address order */
    u32 size;              /* header + payload bytes */
    u8 kind;               /* 0 when the block is free, 2 for tile data, 3 for a decoded block */
    u8 sub;                /* bank the block belongs to */
    u16 id;                /* record index within that bank */
};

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

extern struct ObjListHead gObjLists;
extern struct BlockRec gSpriteBlockRecs;
extern u8 *gModelCtx;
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
/* The object-list routines copied into a heap block: gSpriteSortRoutine is the block itself and its
 * first routine (sorts the object list, called with (head, head + 0xA14)), gSpriteEmitRoutine writes
 * the objects to OAM and returns the next OAM entry, gSpriteThirdRoutine a third routine. */
extern u32 gSpriteSortRoutine;
extern u32 gSpriteEmitRoutine;
/* Bit i set: sprite-command handler i (gSpriteCmdHandlers[i]) has been loaded into its own heap block. */
/* SPRITE_CMD_HANDLER_COUNT sprite-command handlers, Thumb addresses (block + 1), called by
 * the sprite script interpreter in gfx/line_draw.c. */

#define SPRITE_CMD_HANDLER_COUNT 6
#define THUMB_BIT 1 /* set in the address of a Thumb routine */

struct RecordSource
{
    u8 filler0[0x48];
    u32 *rec;
    u32 unk4C;
    u32 unk50;
};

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
void release_timers_0908(void *arg)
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

    gModelCtx = (u8 *)obj;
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
        obj->slots0C[i] |= OBJ_SLOT_FREE;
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
    struct ObjNode *obj = list->first;
    struct ObjNode *earlier;
    u16 rangeNext;
    u8 palNext;
    u32 oamPos;
    s32 palShared;
    s32 rangeShared;

    list->unk02 = 0;
    ((void (*)(void *, u32))gSpriteThirdRoutine)(list->buf3C, 0x82);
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
                        if (!(earlier->flags & 0x20)
                            && (earlier->unk1E & 0xF) == (obj->unk1E & 0xF)
                            && ((struct ObjId1A *)&earlier->unk1A)->lo == ((struct ObjId1A *)&obj->unk1A)->lo
                            && ((struct ObjId1A *)&earlier->unk1A)->hi == ((struct ObjId1A *)&obj->unk1A)->hi
                            && earlier->unk22 == obj->unk22
                            && earlier->unk04 == obj->unk04
                            && earlier->unk08 == obj->unk08
                            && earlier->unk0C == obj->unk0C
                            && (earlier->unk11 & 0xC0) == (obj->unk11 & 0xC0))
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
                        ((struct ObjBits10 *)&obj->unk10)->pal = (earlier->unk10 & 0x3E) >> 1;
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
                            if (*(u32 *)earlier->block48 == 0 && !(earlier->flags & 0x20)
                                && (earlier->unk1E & 0xF) == (obj->unk1E & 0xF)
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
                oamPos = obj_gfx_step((struct GfxSprite *)obj, oamPos, (u32)(&list->unk02));
                palNext += ((u32)*(u16 *)&obj->unk10 << 22) >> 28;
                if (obj->block44 != 0 && !rangeShared)
                    rangeNext += obj->rangeLen;
            }
            obj = obj->next;
        } while (obj != NULL);
        list->unk38 = oamPos;
    }
}
