#include "global.h"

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
#define OBJ_SLOT_KIND(slot) (((slot) >> 10) & 0xF)
#define OBJ_SLOT_ID(slot) ((slot) & 0x3FF)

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

extern struct ObjListHead gUnk_0203FFB8;
void heap_free(void *p);
extern u16 gUnk_0203FFC4[];
extern struct BlockRec gUnk_0203FFA8;
extern void *gModelCtx;
extern u8 *gMemRoutines;
extern const u8 gHeapTagSpriteNodes[];
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void setup_sprite_buffers(u32 a3);
void init_node_list(struct NodeRec *node, u32 count);

struct ObjFlags12
{
    u8 b0 : 1;
    u8 lo12 : 2;
    u8 b34 : 2;
    u8 bit5 : 1;
    u8 b67 : 2;
};

struct Lo2Bits
{
    u8 lo2 : 2;
    u8 rest : 6;
};

struct Flags13Bits
{
    u8 lo2 : 2;
    u8 bit2 : 1; /* OBJ_OWNS_BLOCK48 */
    u8 bit3 : 1; /* OBJ_OWNS_BLOCK44 */
    u8 rest : 4;
};

/* ObjNode.unk1E: bank of the tile data (lo) and of the parts (hi) */
struct Nibbles8
{
    u8 lo : 4;
    u8 hi : 4;
};

/* ObjNode.unk00-unk0B as halfwords: screen position and the four affine values (create_obj_de4) */
struct ObjPlace
{
    s16 x;
    s16 y;
    u16 affine[4];
};

/* ObjNode.flags13: the object allocated the block itself (obj_setup_blocks), so it frees it, or
 * hands it on to another object that shares it. */
#define OBJ_OWNS_BLOCK48 4 /* block48, a kind-2 block from alloc_list_entry */
#define OBJ_OWNS_BLOCK44 8 /* block44, a kind-3 block */

/* ObjNode.flags bit 5: the object is queued for a sprite refresh (obj_queue_update). */
#define OBJ_FLAG_REFRESH 0x20

extern u16 gUnk_0203FFC0;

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

u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void sprite_step_e6a0(struct ObjNode *obj);
u32 find_obj_1a2c(struct ObjNode *p, u32 mode);
void release_obj_131c(struct ObjNode *obj);
void obj_release_blocks(struct ObjNode *obj);
void release_block(void *node);
extern const u32 gTableEntryRows[];
extern u16 **gBankRecordTablePtrs[];
extern u8 *gWindowData[];
extern u8 *gPartCounts[];
extern s32 *gPartListsA[];
extern s32 *gPartListsB[];
u32 read_varlen_plus1(u8 *p);
void obj_setup_blocks(struct ObjNode *obj, u32 payload, u8 *table, s32 arg4, s32 size, s32 sizeB, s32 direct, s32 arg8);
void *find_list_entry(u32 kind, u8 sub, u16 id);
void *alloc_list_entry(s32 kind, u32 size, u8 sub, u16 id);
void decode_e400(void *dst, u16 *src);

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

extern u8 gSys[];
/* The object-list routines copied into a heap block: gUnk_03000D48 is the block itself and its
 * first routine (sorts the object list, called with (head, head + 0xA14)), gUnk_03000D4C writes
 * the objects to OAM and returns the next OAM entry, gUnk_03000D50 a third routine. */
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u32 gUnk_03000D50;
/* Bit i set: sprite-command handler i (gUnk_03000D58[i]) has been loaded into its own heap block. */
extern u8 gUnk_03000D70;
/* SPRITE_CMD_HANDLER_COUNT sprite-command handlers, Thumb addresses (block + 1), called by
 * the sprite script interpreter in code_0801D358. */
extern u32 gUnk_03000D58[];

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
 * (gUnk_03000D48, with its entry points gUnk_03000D4C / gUnk_03000D50) and every loaded
 * sprite-command handler (gUnk_03000D58[i] where bit i of gUnk_03000D70 is set, its Thumb bit
 * removed to get the block back), then marks them all unloaded. */
void release_timers_0908(void)
{
    s32 i;
    u32 *handler;

    heap_free((void *)gUnk_03000D48);
    gUnk_03000D48 = 0;
    gUnk_03000D4C = 0;
    gUnk_03000D50 = 0;
    for (i = 0; i < SPRITE_CMD_HANDLER_COUNT; i++)
    {
        if ((gUnk_03000D70 >> i) & 1)
        {
            handler = &gUnk_03000D58[i];
            *handler = *handler - THUMB_BIT;
            heap_free((void *)*handler);
            *handler = 0;
        }
    }
    gUnk_03000D70 = 0;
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
    struct ObjListHead *obj = &gUnk_0203FFB8;
    struct BlockRec *aux = &gUnk_0203FFA8;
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
        obj->slots0C[i] |= OBJ_SLOT_FREE;
    obj->buf3C = heap_alloc(0xA28, ((u32)a3 >> 7) ^ 1, gHeapTagSpriteNodes, 0);
    setup_sprite_buffers(a3);
    init_node_list(obj->buf3C, 0x82);
}

u32 obj_gfx_step(struct ObjNode *obj, u32 value, u8 *ctr);
/* One pass over the list's objects that have flag 0x40: each gets a palette and a tile range, shared
   with an earlier identical object when the list's mode says so (bit 2 for palettes, bit 1 for ranges),
   else the next free palette and range; then the object's graphics are stepped into the OAM. */
void obj_list_pass_0a8c(void)
{
    struct ObjListHead *list = &gUnk_0203FFB8;
    struct ObjNode *obj = list->first;
    struct ObjNode *earlier;
    u16 rangeNext;
    u8 palNext;
    u32 oamPos;
    s32 palShared;
    s32 rangeShared;

    list->unk02 = 0;
    ((void (*)(void *, u32))gUnk_03000D50)(list->buf3C, 0x82);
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
                oamPos = obj_gfx_step(obj, oamPos, &list->unk02);
                palNext += ((u32)*(u16 *)&obj->unk10 << 22) >> 28;
                if (obj->block44 != 0 && !rangeShared)
                    rangeNext += obj->rangeLen;
            }
            obj = obj->next;
        } while (obj != NULL);
        list->unk38 = oamPos;
    }
}

/* When the object's refresh flag (flags bit 5) is set, clears it and the object's lo12 field, and if the object
 * has a unk54 link, claims its object slots again. Its lo2 field (flags13) is then set from the outcome: 0 when
 * the slot claim reports 2, otherwise 1 plus bit 0 of the system byte at 0x888. */
void sprite_update_cd0(struct ObjNode *obj)
{
    s32 result;
    u8 *sys;

    if (obj->flags & 0x20)
    {
        ((struct ObjFlags12 *)&obj->flags)->bit5 = 0;
        ((struct ObjFlags12 *)&obj->flags)->lo12 = 0;
        if (obj->unk54 != 0)
        {
            result = find_or_alloc_obj_slots(obj->unk1E >> 4, obj->unk1C, ((u32)obj->flags29 << 27) >> 31, 1, 1, &obj->slotMask, -1);
            if (result == 2)
                ((struct Lo2Bits *)&obj->flags13)->lo2 = 0;
            else
            {
                sys = gSys;
                ((struct Lo2Bits *)&obj->flags13)->lo2 = ((((u32)sys[0x888] << 26) >> 31) + 1);
            }
        }
    }
}

/* Removes an object from the object list (gUnk_0203FFB8) on its first release (flag 0x20 marks it done).
   Unless another object still shares its slots (find_obj_1a2c), it also frees the slot entries in gUnk_0203FFC4 that
   its slotMask covers. */
void unlink_d54(struct ObjNode *obj)
{
    u16 *slotTable;
    s32 slotMask;
    struct ObjListHead *list;
    struct ObjNode *prev;
    struct ObjNode *next;

    if (!(obj->flags & 0x20))
    {
        obj->flags |= 0x20;
        if (find_obj_1a2c(obj, 2) == 0)
        {
            slotTable = gUnk_0203FFC4;
            slotMask = obj->slotMask;
            if (slotMask != 0)
            {
                do
                {
                    if ((*slotTable & 0x4000) && (slotMask & 1))
                        *slotTable = OBJ_SLOT_FREE;
                    slotTable++;
                    slotMask >>= 1;
                } while (slotMask != 0);
            }
        }
        list = &gUnk_0203FFB8;
        prev = obj->prev;
        if (prev != NULL)
            prev->next = obj->next;
        else
            list->first = obj->next;
        next = obj->next;
        if (next != NULL)
            next->prev = obj->prev;
        else
            list->last = obj->prev;
        obj->next = NULL;
        obj->prev = NULL;
        list->count--;
    }
}


struct ObjNode *create_obj_de4(u32 bank, u32 index, s32 withSize, s32 tiles, s32 frames, s32 size, s32 index2)
{
    struct ObjListHead *list;
    struct ObjNode *obj;
    u32 entryWord;
    u32 none;
    u32 recIndex;
    u32 dataIndex;
    u32 bank2;
    u8 *rec;
    u8 *dataTbl;
    u8 *src;
    u32 palette;
    s32 part;

    if (index != -1)
    {
        if ((index & 0xF000) != 0)
        {
            bank = ((s32)index >> 12) - 1;
            index &= 0xFFF;
        }
        entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
        none = entryWord >> 31;
        recIndex = (entryWord << 5) >> 23;
        dataIndex = (entryWord << 14) >> 23;
        if (index2 == -1)
        {
            bank2 = bank;
            index2 = (entryWord << 23) >> 23;
        }
        else if ((index2 & 0xF000) != 0)
        {
            bank2 = (index2 >> 12) - 1;
            index2 &= 0xFFF;
        }
        else
        {
            bank2 = bank;
        }
        rec = (u8 *)gBankRecordTablePtrs[bank][recIndex];
        dataTbl = gWindowData[bank];
        src = dataTbl + ((u32 *)dataTbl)[dataIndex];
        palette = gPartCounts[bank2][index2];
        {
            u8 *sys = gSys;

            if ((sys[0x888] & 6) == 2 && gPartListsA[bank2] != NULL && !(gUnk_0203FFB8.mode & 4))
                part = gPartListsB[bank2][index2];
            else
                part = gPartListsA[bank2][index2];
        }
        if (tiles == -1)
        {
            s32 minTiles = (rec[4] | ((rec[5] & 1) << 8)) + 1;
            s32 dataTiles = (none == 0) ? read_varlen_plus1(src) >> 5 : 0;

            tiles = dataTiles;
            if (tiles < minTiles)
                tiles = minTiles;
        }
        if (frames == -1)
        {
            if (withSize == 1)
            {
                frames = rec[3] >> 1;
                frames++;
            }
            else
                frames = tiles;
        }
        tiles <<= 5;
        frames <<= 5;
        {
            u8 *base = rec - (rec[0] | (rec[1] << 8));
            u32 perGroup = (rec[6] & 0x7F) + 1;
            u32 groups = base[0];

            if (size == -1)
                size = perGroup * groups + 1;
            size = (size + 3) & ~3;
        }
        obj = alloc_list_entry(1, 0x6C, 0, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, 0x6C);
        ((struct ObjFlags12 *)&obj->unk10)->b0 = 1;
        ((struct ObjPlace *)obj)->x = 0x78;
        ((struct ObjPlace *)obj)->y = 0x50;
        ((struct ObjPlace *)obj)->affine[0] = 0x100;
        ((struct ObjPlace *)obj)->affine[1] = 0x100;
        ((struct ObjPlace *)obj)->affine[2] = 0x100;
        ((struct ObjPlace *)obj)->affine[3] = 0x100;
        ((struct ObjFlags12 *)&obj->flags)->bit5 = 1;
        ((struct Flags13Bits *)&obj->flags13)->rest = palette;
        obj->unk16 = index;
        obj->unk1A = recIndex;
        obj->unk18 = dataIndex;
        obj->unk1C = index2;
        ((struct Nibbles8 *)&obj->unk1E)->lo = bank;
        ((struct Nibbles8 *)&obj->unk1E)->hi = bank2;
        obj->rangeLen = frames;
        obj_setup_blocks(obj, (u32)src, rec, part, tiles, withSize == 1 ? size : 0, none, 0);
    }
    else
    {
        obj = alloc_list_entry(1, 0x6C, 0, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, 0x6C);
        ((struct ObjFlags12 *)&obj->unk10)->b0 = 1;
        ((struct ObjPlace *)obj)->x = 0x78;
        ((struct ObjPlace *)obj)->y = 0x50;
        ((struct ObjPlace *)obj)->affine[0] = 0x100;
        ((struct ObjPlace *)obj)->affine[1] = 0x100;
        ((struct ObjPlace *)obj)->affine[2] = 0x100;
        ((struct ObjPlace *)obj)->affine[3] = 0x100;
        ((struct ObjFlags12 *)&obj->flags)->bit5 = 1;
        obj->unk16 = 0xFFFF;
    }
    list = &gUnk_0203FFB8;
    if (list->first == NULL)
        list->first = obj;
    else
    {
        obj->next = list->last->next;
        list->last->next = obj;
    }
    obj->prev = list->last;
    list->last = obj;
    list->count++;
    return obj;
}

// Gives an object the sprite of table entry `index` in `bank` (an index above 0xFFF names its
// own bank): frees the object's old blocks, looks up the entry's record, graphics data, palette
// and part list, works out how many tiles and bytes the object needs, and allocates its blocks.
void setup_obj_10bc(struct ObjNode *obj, u32 bank, u32 index, s32 withSize, s32 tiles, s32 unused, s32 size, s32 index2)
{
    u32 entryWord;
    u32 noData;
    u32 recIndex;
    u32 dataIndex;
    u32 bank2;
    u8 *rec;
    u8 *dataTbl;
    u8 *dataSrc;
    u32 palette;
    s32 partList;

    if (obj->unk16 != 0xFFFF)
    {
        if (!(obj->flags & 0x20))
        {
            obj->flags |= 0x20;
            if (find_obj_1a2c(obj, 2) == 0)
            {
                u16 *slot = gUnk_0203FFC4;
                s32 mask = obj->slotMask;

                if (mask != 0)
                {
                    do
                    {
                        if ((*slot & 0x4000) && (mask & 1))
                            *slot = 0xFFFF;
                        slot++;
                        mask >>= 1;
                    } while (mask != 0);
                }
            }
        }
        obj_release_blocks(obj);
    }
    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
    noData = entryWord >> 31;
    recIndex = (entryWord << 5) >> 23;
    dataIndex = (entryWord << 14) >> 23;
    if (index2 == -1)
    {
        bank2 = bank;
        index2 = (entryWord << 23) >> 23;
    }
    else if ((index2 & 0xF000) != 0)
    {
        bank2 = (index2 >> 12) - 1;
        index2 &= 0xFFF;
    }
    else
    {
        bank2 = bank;
    }
    rec = (u8 *)gBankRecordTablePtrs[bank][recIndex];
    dataTbl = gWindowData[bank];
    dataSrc = dataTbl + ((u32 *)dataTbl)[dataIndex];
    palette = gPartCounts[bank2][index2];
    {
        u8 *sys = gSys;

        if ((sys[0x888] & 6) == 2 && gPartListsA[bank2] != NULL && !(gUnk_0203FFB8.mode & 4))
            partList = gPartListsB[bank2][index2];
        else
            partList = gPartListsA[bank2][index2];
    }
    if (tiles == -1)
    {
        s32 minTiles = (rec[4] | ((rec[5] & 1) << 8)) + 1;
        s32 dataTiles = (noData == 0) ? read_varlen_plus1(dataSrc) >> 5 : 0;

        tiles = dataTiles;
        if (tiles < minTiles)
            tiles = minTiles;
    }
    if (unused == -1)
        unused = 0;
    tiles <<= 5;
    {
        u8 *base = rec - (rec[0] | (rec[1] << 8));
        u32 perGroup = (rec[6] & 0x7F) + 1;
        u32 groups = base[0];

        if (size == -1)
            size = groups * perGroup + 1;
        size = (size + 3) & ~3;
    }
    ((struct ObjFlags12 *)&obj->flags)->lo12 = 0;
    ((struct Flags13Bits *)&obj->flags13)->rest = palette;
    obj->unk16 = index;
    obj->unk1A = recIndex;
    obj->unk18 = dataIndex;
    obj->unk1C = index2;
    ((struct Nibbles8 *)&obj->unk1E)->lo = bank;
    ((struct Nibbles8 *)&obj->unk1E)->hi = bank2;
    obj_setup_blocks(obj, (u32)dataSrc, rec, partList, tiles, withSize == 1 ? size : 0, noData, 1);
}

/* Releases an object: on its first release, frees the object-slot entries it holds (gUnk_0203FFC4) unless another
   object still shares them, then frees its blocks and unlinks it from the object list (gUnk_0203FFB8). */
void release_obj_131c(struct ObjNode *obj)
{
    u16 *slotTable;
    s32 slotMask;
    struct ObjListHead *list;
    struct ObjNode *prev;
    struct ObjNode *next;

    if (!(obj->flags & 0x20))
    {
        obj->flags |= 0x20;
        if (find_obj_1a2c(obj, 2) == 0)
        {
            slotTable = gUnk_0203FFC4;
            slotMask = obj->slotMask;
            if (slotMask != 0)
            {
                do
                {
                    if ((*slotTable & 0x4000) && (slotMask & 1))
                        *slotTable = 0xFFFF;
                    slotTable++;
                    slotMask >>= 1;
                } while (slotMask != 0);
            }
        }
    }
    obj_release_blocks(obj);
    list = &gUnk_0203FFB8;
    prev = obj->prev;
    if (prev != NULL)
        prev->next = obj->next;
    else
        list->first = obj->next;
    next = obj->next;
    if (next != NULL)
        next->prev = obj->prev;
    else
        list->last = obj->prev;
    release_block(obj);
    list->count--;
}

extern u8 *gMemRoutines;
extern u8 *gWindowData[];
u32 read_varlen_plus1(u8 *p);
void table_register(void *entry);

/*
 * Finds or makes the tile block (list kind 2) of table entry `index` of `bank` (an index with
 * bits 12-15 set picks bank (bits - 1) itself). The entry word gives the record (bits 18-26)
 * and the source data in gWindowData[bank] (bits 9-17); a negative word means no entry.
 * tiles == -1 sizes the block to the larger of the record's tile count and the data's.
 * A new block gets a 0x10-byte header (refcount 1, source, data pointer) and is registered
 * for loading. An existing one is returned only when reuse is nonzero; otherwise NULL.
 */
void *lookup_or_alloc_13b4(u32 bank, u32 index, s32 tiles, u8 reuse)
{
    u32 entryWord;
    u32 recIndex;
    u32 dataIndex;
    u32 minTiles;
    u8 bank8;
    u8 *rec;
    u8 *dataTbl;
    u8 *src;
    void *entry;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
    if ((s32)entryWord >= 0)
    {
        recIndex = (entryWord << 5) >> 23;
        dataIndex = (entryWord << 14) >> 23;
        rec = (u8 *)gBankRecordTablePtrs[bank][recIndex];
        dataTbl = gWindowData[bank];
        src = dataTbl + ((u32 *)dataTbl)[dataIndex];
        if (tiles == -1)
        {
            minTiles = (rec[4] | ((rec[5] & 1) << 8)) + 1;
            tiles = read_varlen_plus1(src) >> 5;
            if ((s32)tiles < (s32)minTiles)
                tiles = minTiles;
        }
        // 32 bytes per 4bpp tile.
        tiles <<= 5;
        bank8 = bank & 0xFF;
        entry = find_list_entry(2, bank8, dataIndex);
        if (entry == NULL)
        {
            entry = alloc_list_entry(2, tiles + 0x10, bank8, dataIndex);
            ((void (*)(u32, void *, u32))gMemRoutines)(0, entry, tiles + 0x10);
            *(u32 *)entry = 1;
            *(u8 **)((u8 *)entry + 4) = src;
            *(u8 **)((u8 *)entry + 8) = (u8 *)entry + 0x10;
            *(u32 *)((u8 *)entry + 0xC) = 0;
            table_register(entry);
        }
        else if (reuse == 0)
            return NULL;
        return entry;
    }
    return NULL;
}

/*
 * Finds or makes the decoded block (list kind 3) of the record behind table entry `index` of
 * `bank` (an index with bits 12-15 set picks bank (bits - 1) itself; entry word bits 18-26 give
 * the record). A record whose u16 at +2 is nonzero keeps its block prebuilt that many bytes
 * before itself. Otherwise the block is decode_e400's output: size == -1 sizes it to
 * groups * (count + 1) + 1 bytes, rounded up to a word. A new block is decoded from the record;
 * an existing one is returned only when reuse is nonzero, otherwise NULL.
 */
void *lookup_or_alloc_14b8(u32 bank, u32 index, s32 size, u8 reuse)
{
    u8 *rec;
    void *block;
    u32 recIndex;
    u32 prebuiltOfs;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    recIndex = (*(u32 *)(gTableEntryRows[bank] + (index << 2)) & 0x7FFFFFF) >> 0x12;
    rec = (u8 *)gBankRecordTablePtrs[bank][recIndex];
    prebuiltOfs = rec[2] | (rec[3] << 8);
    if (prebuiltOfs == 0)
    {
        u8 *base = rec - (rec[0] | (rec[1] << 8));
        u32 perGroup = (rec[6] & 0x7F) + 1;
        u32 groups = base[0];

        if (size == -1)
            size = perGroup * groups + 1;
        size = (size + 3) & 0xFFFFFFFC;
        block = find_list_entry(3, bank & 0xFF, recIndex);
        if (block == NULL)
        {
            block = alloc_list_entry(3, size, bank & 0xFF, recIndex);
            decode_e400(block, (u16 *)rec);
        }
        else if (reuse == 0)
            return NULL;
    }
    else
        block = rec - prebuiltOfs;
    return block;
}

/* Slot `slot` is not in the free-slot mask `mask` (bit i = slot i free). */
static inline u32 slot_taken(u16 mask, s32 slot)
{
    return (mask & (1 << slot)) == 0;
}

/* The lowest bit of v's low byte is clear. */
static inline u32 low_byte_bit_clear(s32 v)
{
    return ((u8)v ^ 1) & 1;
}

void cpu_set(const void *src, void *dst, u32 ctl);
u32 find_or_alloc_obj_slots(u32 bank, u32 index, u32 shared, u32 noCopy, u32 flag, void *outMask, s32 slot)
{
    struct ObjListHead *list;
    u16 freeMask;
    u16 found;
    u32 first;
    s32 i;
    s32 count;
    u8 *src;
    s32 n;
    u16 *slots;

    list = &gUnk_0203FFB8;
    freeMask = 0;
    found = 0;
    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    first = list->unk04;
    slots = (u16 *)0x0203FFC4;
    for (i = first; i < 16; i++)
    {
        u16 *entry = &slots[i];

        if (*entry != OBJ_SLOT_FREE)
        {
            if (slot == -1)
            {
                if (shared == 0)
                {
                    u16 busy = *entry & 0x8000;
                    u32 kind = OBJ_SLOT_KIND(*entry);
                    u32 id = OBJ_SLOT_ID(*entry);

                    if (bank == kind && index == id && busy == 0)
                        found |= 1 << i;
                }
            }
            else if (slot == i)
                return 1;
        }
        else
            freeMask |= 1 << i;
    }
    if (found == 0)
    {
        count = gPartCounts[bank][index];
        {
            u8 *sys = gSys;

            if ((sys[0x888] & 6) == 2 && gPartListsA[bank] != NULL && !(((struct ObjListHead *)0x0203FFB8)->mode & 4))
                src = (u8 *)gPartListsB[bank][index];
            else
                src = (u8 *)gPartListsA[bank][index];
        }
        if (slot == -1)
            slot = first;
        for (n = 0; n < count; n++)
        {
            u32 key = (shared << 15) | (flag << 14) | (bank << 10) | index;

            while (low_byte_bit_clear(freeMask >> slot))
            {
                slot++;
                if (slot == 16)
                    goto full;
            }
            found |= 1 << slot;
            slots[slot] = key;
            if (noCopy == 0)
            {
                cpu_set(src + n * 0x20, (u8 *)0x02000280 + slot * 32, 0x10);
                *(u16 *)gSys |= 1 << slot;
            }
            slot++;
        }
        *(u16 *)outMask = found;
        return 0;
    full:
        *(u16 *)outMask = found;
        return 1;
    }
    *(u16 *)outMask = found;
    return 2;
}

/* Frees every slot from list->unk04 on that belongs to (group, id); returns a mask of the freed
   slots (bit i = slot i). Same as obj_lists_fill_free. */
static inline u16 free_slots_matching(struct ObjListHead *list, u32 group, u32 id)
{
    u16 *slots;
    u16 *p;
    u16 mask;
    s32 i;
    u32 kindField;
    u32 idField;

    slots = list->slots0C;
    mask = 0;
    for (i = list->unk04; i < 16; i++)
    {
        p = &slots[i];
        if (*p != OBJ_SLOT_FREE)
        {
            kindField = OBJ_SLOT_KIND(*p);
            idField = OBJ_SLOT_ID(*p);
            if (group == kindField && id == idField)
            {
                *p = OBJ_SLOT_FREE;
                mask |= 1 << i;
            }
        }
    }
    return mask;
}

/* Frees slot `slotIndex` of the object list together with every other slot (from list->unk04 on)
   owned by the same kind and id. Returns the mask of freed slots, or 0 if the slot was free. */
u16 free_matching_slots_1930(u32 slotIndex)
{
    struct ObjListHead *list;
    u16 *slots;
    u32 kind;
    u32 id;
    u16 freedMask;

    list = &gUnk_0203FFB8;
    slots = list->slots0C;
    freedMask = 0;
    if (slots[slotIndex] != OBJ_SLOT_FREE)
    {
        kind = OBJ_SLOT_KIND(slots[slotIndex]);
        id = OBJ_SLOT_ID(slots[slotIndex]);
        freedMask = free_slots_matching(list, kind, id);
    }
    return freedMask;
}

/* Looks for another object in the list (gUnk_0203FFB8) that shares something with `obj`, so a
 * resource is freed only when its last user goes. mode 2: a live object (flags bit 5 clear,
 * flags29 bit 4 clear) with the same key (the u32 at unk1C, masked to 0x00F0FFFF), which shares
 * obj's slots. Other modes need the same low nibble of unk1E too, and then: 0 the same unk18
 * (block48), 1 the same unk1A (block44), 3 the same rangeStart, 4 the same unk18 with no block44.
 * Returns the object found, or 0. */
u32 find_obj_1a2c(struct ObjNode *obj, u32 mode)
{
    struct ObjNode *other;

    other = gUnk_0203FFB8.first;
    if (other == NULL)
        return 0;
    if (mode == 2)
    {
        do
        {
            if (other != obj && !(other->flags & 0x20) && !(other->flags29 & 0x10)
                && (*(u32 *)&other->unk1C & 0x00F0FFFF) == (*(u32 *)&obj->unk1C & 0x00F0FFFF))
                return (u32)other;
            other = other->next;
        } while (other != NULL);
        return 0;
    }
    do
    {
        if (other != obj && (other->unk1E & 0xF) == (obj->unk1E & 0xF))
        {
            if ((mode == 0 && other->unk18 == obj->unk18)
                || (mode == 1 && other->unk1A == obj->unk1A)
                || (mode == 3 && other->rangeStart == obj->rangeStart)
                || (mode == 4 && other->unk18 == obj->unk18 && other->block44 == 0))
                return (u32)other;
        }
        other = other->next;
    } while (other != NULL);
    return 0;
}

static inline u8 *find_block_kind(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *rec = gUnk_0203FFB8.firstBlock;

    do
    {
        if (rec->kind == kind && rec->sub == sub && rec->id == id)
            return (u8 *)rec - (rec->size - 0x10);
        rec = rec->next;
    } while (rec != NULL);
    return NULL;
}

/* Gives obj its data and link blocks: shares a block with another object that uses the same data
 * (find_block_kind) or allocates one, and points obj's data at it. A link block (kind 3) holds the
 * object's offset table, or table - w when the table carries one. Without a link block, obj takes
 * a range from the bump allocator (gUnk_0203FFC0), or the range of an object sharing its data. */
void obj_setup_blocks(struct ObjNode *obj, u32 dataSrc, u8 *table, s32 partList, s32 tileBytes, s32 linkBytes, s32 inPlace, s32 noRange)
{
    u8 *sharedBlk;
    u8 *linkBlk;
    u32 linkOffset;
    struct ObjNode *sharer;
    u8 *newBlk;

    if (inPlace == 0)
    {
        sharedBlk = find_block_kind(2, ((u32)obj->unk1E << 28) >> 28, obj->unk18);
        if (sharedBlk == NULL)
        {
            newBlk = alloc_list_entry(2, tileBytes + 0x10, ((u32)obj->unk1E << 28) >> 28, obj->unk18);
            obj->block48 = (u32)newBlk;
            obj->block50 = dataSrc;
            obj->block4C = (u32)(newBlk + 0x10);
            fill_record_08f4((struct RecordSource *)obj);
            ((struct Flags13Bits *)&obj->flags13)->bit2 = 1;
        }
        else
        {
            obj->block48 = (u32)sharedBlk;
            obj->block50 = *(u32 *)(sharedBlk + 4);
            obj->block4C = (u32)(sharedBlk + 0x10);
            ((struct Flags13Bits *)&obj->flags13)->bit2 = 0;
        }
    }
    else
    {
        obj->block4C = dataSrc;
        obj->block48 = 0;
        obj->block50 = 0;
    }
    if (linkBytes != 0)
    {
        linkOffset = table[2] | (table[3] << 8);
        if (linkOffset == 0)
        {
            linkBlk = find_block_kind(3, ((u32)obj->unk1E << 28) >> 28, obj->unk1A);
            if (linkBlk == NULL)
            {
                linkBlk = alloc_list_entry(3, linkBytes, ((u32)obj->unk1E << 28) >> 28, obj->unk1A);
                ((struct Flags13Bits *)&obj->flags13)->bit3 = 1;
            }
            else
                ((struct Flags13Bits *)&obj->flags13)->bit3 = 0;
        }
        else
            linkBlk = table - linkOffset;
        obj->block44 = (u32)linkBlk;
    }
    else if (noRange == 0)
    {
        sharer = (struct ObjNode *)find_obj_1a2c(obj, 4);
        if (sharer == NULL)
        {
            obj->rangeStart = gUnk_0203FFC0;
            gUnk_0203FFC0 += tileBytes;
        }
        else
            obj->rangeStart = sharer->rangeStart;
        obj->block44 = 0;
    }
    obj->unk38 = table;
    obj->unk54 = partList;
    obj->unk58 = 0;
}

/* Frees obj's blocks as it goes: a block it owns (block48, block44) is freed unless another object
 * shares it (find_obj_1a2c), which then becomes its owner. block44 above 0x07FFFFFF is in ROM and
 * never freed. With no block44, obj took its range from the top of the list's bump allocator
 * (rangeEnd), which is given back if obj's range is the topmost one and nobody else uses it. */
void obj_release_blocks(struct ObjNode *obj)
{
    struct ObjNode *sharer;
    struct ObjListHead *list;

    if (obj->block48 != 0 && (obj->flags13 & OBJ_OWNS_BLOCK48))
    {
        sharer = (struct ObjNode *)find_obj_1a2c(obj, 0);
        if (sharer == NULL)
            release_block((void *)obj->block48);
        else
            sharer->flags13 |= OBJ_OWNS_BLOCK48;
    }
    if (obj->block44 != 0)
    {
        if (obj->block44 <= 0x07FFFFFF && (obj->flags13 & OBJ_OWNS_BLOCK44))
        {
            sharer = (struct ObjNode *)find_obj_1a2c(obj, 1);
            if (sharer == NULL)
                release_block((void *)obj->block44);
            else
                sharer->flags13 |= OBJ_OWNS_BLOCK44;
        }
    }
    else
    {
        list = &gUnk_0203FFB8;
        if (obj->rangeStart + obj->rangeLen == list->rangeEnd)
        {
            if (find_obj_1a2c(obj, 3) == 0)
                list->rangeEnd -= obj->rangeLen;
        }
    }
}

/* First-fit allocator over the block list in gUnk_0203FFB8: finds a free block (kind 0) big enough for a
 * 16-byte-aligned payload plus its 0x10-byte header, splits off the rest when it is large enough, marks the
 * block as kind/sub/id and clears the start of the payload for kinds 2 and 3. Returns the payload, or NULL. */
void *alloc_list_entry(s32 kind, u32 payloadSize, u8 sub, u16 id)
{
    struct BlockRec *block = gUnk_0203FFB8.firstBlock;
    struct BlockRec *freeBlk;
    struct BlockRec *nextBlk;
    u8 *payload;
    u32 blockSize;

    payloadSize += 0xF;
    payloadSize &= ~0xF;
    payloadSize += 0x10;
    do
    {
        blockSize = block->size;
        if (block->kind == 0 && (s32)blockSize >= (s32)payloadSize)
        {
            if (blockSize >= payloadSize + 0x10)
            {
                freeBlk = (struct BlockRec *)((u8 *)block - payloadSize);
                freeBlk->prev = block;
                nextBlk = block->next;
                freeBlk->next = nextBlk;
                if (nextBlk != NULL)
                    nextBlk->prev = freeBlk;
                freeBlk->size = block->size - payloadSize;
                freeBlk->kind = 0;
                block->next = freeBlk;
                block->size = payloadSize;
            }
            else
            {
                block->size = blockSize;
            }
            block->kind = kind;
            block->sub = sub;
            block->id = id;
            payload = (u8 *)block - (block->size - 0x10);
            switch (kind)
            {
            case 1:
                break;
            case 2:
                *(u32 *)payload = 0;
                break;
            case 3:
                *payload = 0;
                break;
            }
            return payload;
        }
        block = block->next;
    } while (block != NULL);
    return NULL;
}

/* Frees the block whose payload is node: marks it free and merges it with the free block after
   it and the free block before it, when there are any. */
void release_block(void *node)
{
    struct BlockRec *rec;
    struct BlockRec *prev;
    struct BlockRec *next;
    struct BlockRec *after;

    if (node != NULL)
    {
        rec = *(struct BlockRec **)((u8 *)node - 0x10);
        prev = rec->prev;
        next = rec->next;
        rec->kind = 0;
        if (next != NULL && next->kind == 0)
        {
            rec->size += next->size;
            after = next->next;
            rec->next = after;
            if (after != NULL)
                after->prev = rec;
        }
        if (prev != NULL && prev->kind == 0)
        {
            prev->size += rec->size;
            after = rec->next;
            prev->next = after;
            if (after != NULL)
                after->prev = prev;
        }
    }
}

/* Finds the heap block with list kind `kind`, bank `sub` and index `id` (see alloc_list_entry) and
   returns its payload, or NULL when there is none. The payload sits below the block's header. */
void *find_list_entry(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *block = gUnk_0203FFB8.firstBlock;

    do
    {
        if (block->kind == kind && block->sub == sub && block->id == id)
            return (u8 *)block - (block->size - 0x10);
        block = block->next;
    } while (block != NULL);
    return NULL;
}

/* Frees every slot of the object list (from list->unk04 on) owned by this kind and id, and returns
   the mask of the freed slots (bit i = slot i). */
u16 obj_lists_fill_free(u32 kind, u32 id)
{
    return free_slots_matching(&gUnk_0203FFB8, kind, id);
}

extern const u32 gTableEntryRows[];

/* Returns the address of entry `index` of ROM table `bank` (4-byte entries). An index with bits 12-15
   set, like a sprite id 0x2xxx, names its own bank instead: bank = (index >> 12) - 1, and index
   keeps its low 12 bits. */
u32 rom_table_ptr(u32 bank, u32 index)
{
    if (index & 0xF000)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    return gTableEntryRows[bank] + (index << 2);
}

void sprite_update_cd0(struct ObjNode *obj);

extern u8 gSys[];
extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u32 gUnk_03000D50;
extern u8 gUnk_03000D70;
extern u32 gUnk_03000D58[];
/* Queues an object whose refresh flag (OBJ_FLAG_REFRESH) is set: if it is not in the object list
   yet, it is appended to the end of gUnk_0203FFB8, then its sprite is refreshed (sprite_update_cd0). */
void obj_queue_update(struct ObjNode *obj)
{
    struct ObjListHead *list;

    if (obj->flags & OBJ_FLAG_REFRESH)
    {
        if (obj->prev == obj->next)
        {
            list = &gUnk_0203FFB8;
            if (list->first == NULL)
                list->first = obj;
            else
            {
                obj->next = (*(struct ObjNode *volatile *)&list->last)->next;
                list->last->next = obj;
            }
            obj->prev = list->last;
            list->last = obj;
            list->count++;
        }
        sprite_update_cd0(obj);
    }
}

/* Releases an object: on its first release (flags bit 5 marks it), frees the object-slot entries it holds in
 * gUnk_0203FFC4. Nothing is freed while another object still shares the slots (find_obj_1a2c). Each entry under
 * the object's slotMask that has bit 14 set is set to 0xFFFF. */
void obj_release_slots(struct ObjNode *obj)
{
    u16 *slot;
    s32 mask;

    if (!(obj->flags & 0x20))
    {
        obj->flags |= 0x20;
        if (find_obj_1a2c(obj, 2) == 0)
        {
            slot = gUnk_0203FFC4;
            mask = obj->slotMask;
            if (mask != 0)
            {
                do
                {
                    if ((*slot & 0x4000) && (mask & 1))
                        *slot = 0xFFFF;
                    slot++;
                    mask >>= 1;
                } while (mask != 0);
            }
        }
    }
}

/* Runs one frame for every object in the global object list. Active objects step their sprite;
   one that's marked finished is released according to its kind (slot-based or the 131C kind). The
   next pointer is read first, since the object may be freed. */
void update_obj_list(void)
{
    struct ObjNode *obj = gUnk_0203FFB8.first;
    struct ObjNode *next;
    u32 kind;

    if (obj != NULL)
    {
        do
        {
            next = obj->next;
            if (obj->flags29 & 0x40)
            {
                sprite_step_e6a0(obj);
                if (obj->flags & 8)
                {
                    kind = obj->flags & 6;
                    if (kind == 4)
                        obj_release_slots(obj);
                    else if (kind == 6)
                        release_obj_131c(obj);
                }
            }
            obj = next;
        } while (obj != NULL);
    }
}
