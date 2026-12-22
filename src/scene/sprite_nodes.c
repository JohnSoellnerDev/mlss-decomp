/* Sprite node list: copy of in-use nodes, sort, init and the object list pass. */

#include "global.h"
#include "gfx/sprite_parts.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/sprite.h"

/* ObjListHead.palSlots: 16 slot words, OBJ_SLOT_FREE when unused, otherwise the owner's kind
   (bits 10-13) and id (bits 0-9). */
#define OBJ_SLOT_FREE 0xFFFF

extern struct BlockRec gSpriteBlockRecs;
extern const u8 gHeapTagSpriteNodes[];

/* Sprite.unk1A as its two bytes. */
struct ObjId1A
{
    u8 lo;
    u8 hi;
};

/* Copies the attributes of the nodes in use after head to the OAM entries from dst on. Returns the entry after
 * the last one written. */
struct OamSlot *iwram_routine_03006c53(struct OamNode *head, struct OamSlot *dst)
{
    struct OamSlot *out = dst;

    while ((head = head->next) != NULL)
    {
        if (head->attr3 == 0)
        {
            u32 attr01 = *(u32 *)&head->attr0;
            u16 attr2 = head->attr2;

            out->attr01 = attr01;
            out->attr2 = attr2;
            out++;
        }
    }
    return out;
}

/* Insertion sort of the sprite node list by key, up to stop: each node is linked back in front of
   the nodes before it whose key is larger, so the list comes out in ascending key order. */
void sort_node_list(struct OamNode *list, struct OamNode *stop)
{
    struct OamNode *node = list->next;
    struct OamNode *left;
    struct OamNode *lastMoved;
    struct OamNode *before;
    struct OamNode *after;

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
void init_node_flags(struct OamNode *first, s32 nodeCount)
{
    s32 remaining;

    nodeCount--;
    remaining = nodeCount;
    first->key = 0;
    first++;
    while (remaining != 0)
    {
        first->attr3 = OAM_NODE_UNUSED;
        remaining--;
        first++;
    }
}

/* Links `count` nodes of a buffer into a doubly linked list, each marked unused with key -1. */
void init_node_list(struct OamNode *node, u32 count)
{
    struct OamNode *prev = NULL;
    struct OamNode *next;

    while (count != 0)
    {
        node->attr3 = OAM_NODE_UNUSED;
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

/* Sets the unpacking of the sprite's packed tiles to pending. */
void fill_record_08f4(struct Sprite *src)
{
    struct UnpackJob *job = src->tileJob;

    job->state = UNPACK_PENDING;
    job->src = src->packedTiles;
    job->dst = src->tiles;
    job->unkC = 0;
}

/* Frees the routines copied into RAM for drawing objects: the object-list routine block
 * (gSpriteSortRoutine, with its entry points gSpriteEmitRoutine / gSpriteThirdRoutine) and every loaded
 * sprite-command handler (gSpriteCmdHandlers[i] where bit i of gSpriteHandlerMask is set, its Thumb bit
 * removed to get the block back), then marks them all unloaded. */
void release_timers_0908(void)
{
    s32 i;
    u32 *handler;

    heap_free(gSpriteSortRoutine);
    gSpriteSortRoutine = NULL;
    gSpriteEmitRoutine = NULL;
    gSpriteThirdRoutine = NULL;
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
#define SET_BYTE_PAIR(start, cursor, v) \
    do                                  \
    {                                   \
        (start) = (v);                  \
        (cursor) = (v);                 \
    } while (0)

/* Sets up the object list and the heap: gModelCtx points at the list head, the heap's first block
   record becomes one free block covering EWRAM up to the list, the head is cleared and gets its
   tile range end (a0), slot start (a1) and palette start (a2), all 16 slots are marked free, and
   the buffer for the OAM nodes is allocated (from heap pool 0 when bit 7 of a3 is set, else pool 1)
   and filled with free nodes after the sprite buffers are set up from a3. */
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
    MEM_FILL(0, obj, 0x40);
    obj->rangeEnd = obj->unk0A = a0;
    SET_BYTE_PAIR(obj->unk04, obj->unk03, a1);
    SET_BYTE_PAIR(obj->unk06, obj->unk05, a2);
    obj->firstBlock = aux;
    for (i = 0; i < 16; i++)
        obj->palSlots[i] |= OBJ_SLOT_FREE;
    obj->oamNodes =
        heap_alloc(OAM_NODE_COUNT * sizeof(struct OamNode), (a3 >> 7) ^ 1, gHeapTagSpriteNodes, 0);
    setup_sprite_buffers(a3);
    init_node_list(obj->oamNodes, OAM_NODE_COUNT);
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
    struct OamNode *node;
    s32 palShared;
    s32 rangeShared;

    list->oamUsed = 0;
    gSpriteThirdRoutine(list->oamNodes, OAM_NODE_COUNT);
    if (obj != NULL)
    {
        rangeNext = list->rangeEnd;
        palNext = list->unk06;
        node = list->oamNodes->next;
        do
        {
            if (obj->gfx.bits.loaded)
            {
                if (list->mode & 2)
                {
                    palShared = 0;
                    earlier = list->first;
                    while (earlier != obj)
                    {
                        if (!earlier->flags.bits.refresh &&
                            earlier->banks.bits.bank == obj->banks.bits.bank &&
                            ((struct ObjId1A *)&earlier->animSetId)->lo ==
                                ((struct ObjId1A *)&obj->animSetId)->lo &&
                            ((struct ObjId1A *)&earlier->animSetId)->hi ==
                                ((struct ObjId1A *)&obj->animSetId)->hi &&
                            earlier->cell == obj->cell && earlier->scaleX == obj->scaleX &&
                            earlier->scaleY == obj->scaleY && earlier->stretchX == obj->stretchX &&
                            earlier->stretchY == obj->stretchY && earlier->rotation == obj->rotation &&
                            earlier->oam.bits.flipX == obj->oam.bits.flipX &&
                            earlier->oam.bits.flipY == obj->oam.bits.flipY)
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
                        obj->oam.bits.affineSlot = earlier->oam.bits.affineSlot;
                        obj->gfx.bits.sharesAffine = 1;
                    }
                    else
                    {
                        obj->oam.bits.affineSlot = palNext;
                        obj->gfx.bits.sharesAffine = 0;
                    }
                }
                else
                {
                    obj->oam.bits.affineSlot = palNext;
                    obj->gfx.bits.sharesAffine = 0;
                }
                rangeShared = 0;
                if (obj->tileMap != NULL)
                {
                    if (list->mode & 1)
                    {
                        earlier = list->first;
                        while (earlier != obj)
                        {
                            if (earlier->tileJob->state == UNPACK_DONE && !earlier->flags.bits.refresh &&
                                earlier->banks.bits.bank == obj->banks.bits.bank &&
                                earlier->tilesId == obj->tilesId && earlier->animSetId == obj->animSetId &&
                                earlier->cell == obj->cell)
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
                            obj->vramOffset = earlier->vramOffset;
                            obj->gfx.bits.sharesTiles = 1;
                        }
                        else
                        {
                            obj->vramOffset = rangeNext;
                            obj->gfx.bits.sharesTiles = 0;
                        }
                    }
                    else
                    {
                        obj->vramOffset = rangeNext;
                        obj->gfx.bits.sharesTiles = 0;
                    }
                }
                node = obj_gfx_step(obj, node, &list->oamUsed);
                palNext += obj->oam.bits.affineCount;
                if (obj->tileMap != NULL && !rangeShared)
                    rangeNext += obj->vramSize;
            }
            obj = obj->next;
        } while (obj != NULL);
        list->oamCur = node;
    }
}
