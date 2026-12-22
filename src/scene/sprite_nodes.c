/* The sprite list: the nodes that sort the OAM entries of a frame, setting up the sprite code, and drawing
 * all sprites. */

#include "global.h"
#include "gfx/sprite_parts.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "globals.h"
#include "struct/sprite.h"

extern struct BlockRec gFirstSpriteBlock;
extern const u8 gHeapTagSpriteNodes[];

#define SPRITE_HEAP_SIZE 0x3FFB8 /* all of EWRAM below gObjLists */

#define SPRITE_HEAP_SIZE 0x3FFB8 /* all of EWRAM below gObjLists */

/* Copies the nodes in use after head to the OAM entries from dst on and returns the end. This is the C
 * version of oam_nodes_write_routine, which the game runs from RAM. */
struct OamSlot *oam_nodes_write(struct OamNode *head, struct OamSlot *dst)
{
    struct OamSlot *out = dst;

    while ((head = head->next) != NULL)
    {
        if (head->attr3 == 0)
        {
            u32 attr01 = *(u32 *)&head->attr0;
            u16 attr2 = head->attr2;

            out->attr01 = attr01;
            out->attr2.half = attr2;
            out++;
        }
    }
    return out;
}

/* Insertion sort of the nodes up to stop by their key (C version of oam_nodes_sort_routine). */
void oam_nodes_sort(struct OamNode *list, struct OamNode *stop)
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

/* Marks all nodes behind the first one as unused (C version of oam_nodes_clear_routine). */
void oam_nodes_clear(struct OamNode *first, s32 nodeCount)
{
    nodeCount--;
    first->key = 0;
    for (first++; nodeCount != 0; nodeCount--, first++)
        first->attr3 = OAM_NODE_UNUSED;
}

/* Links the nodes of a buffer into a list. */
void oam_nodes_link(struct OamNode *node, u32 count)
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
        /* never true, but without it the compiler reuses `next` for the step */
        if (prev != node)
            next = NULL;
        node++;
    }
    (node - 1)->next = NULL;
}

/* The sprite's packed tiles are to be unpacked. */
void sprite_init_unpack_job(struct Sprite *src)
{
    struct UnpackJob *job = src->tileJob;

    job->state = UNPACK_PENDING;
    job->src = src->packedTiles;
    job->dst = src->tiles;
    job->unkC = 0;
}

/* Frees the drawing routines that sprite_routines_init copied to RAM. */
void sprite_routines_free(void)
{
    s32 i;

    heap_free(gSortOamNodes);
    gSortOamNodes = NULL;
    gWriteOamNodes = NULL;
    gClearOamNodes = NULL;
    for (i = 0; i < SPRITE_CMD_HANDLER_COUNT; i++)
    {
        if ((gDrawPartsInRam >> i) & 1)
        {
            DrawPartsFn **handler = &gDrawPartsRoutines[i];

            *handler = (DrawPartsFn *)((u8 *)*handler - THUMB_BIT);
            heap_free(*handler);
            *handler = NULL;
        }
    }
    gDrawPartsInRam = 0;
}

/* Sprite.animSetId as its two bytes, which are compared one by one */
struct IdBytes
{
    u8 low;
    u8 high;
};

#define ANIM_SET_ID(sprite) ((struct IdBytes *)&(sprite)->animSetId)

/* A start value and the copy that is never changed */
/* A start value and the copy that is never changed */
#define SET_FIRST(first, initial, v) \
    do                               \
    {                                \
        (first) = (v);               \
        (initial) = (v);             \
    } while (0)

/* Sets up the sprite list and the sprite heap. The OBJ VRAM below vramEnd, the palettes below firstPalette
 * and the affine matrices below firstAffine are not for sprites. routines: a bit for each drawing routine
 * that is to run from RAM; bit 7: the OAM nodes go into heap pool 0. */
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines)
{
    struct ObjListHead *list = &gObjLists;
    struct BlockRec *block = &gFirstSpriteBlock;
    s32 i;

    gModelCtx = list;
    block->next = NULL;
    block->prev = NULL;
    block->size = SPRITE_HEAP_SIZE;
    block->kind = 0;
    MEM_FILL(0, list, 0x40);
    list->vramEnd = list->initialVramEnd = vramEnd;
    SET_FIRST(list->firstPalette, list->initialPalette, firstPalette);
    SET_FIRST(list->firstAffine, list->initialAffine, firstAffine);
    list->firstBlock = block;
    for (i = 0; i < 16; i++)
        list->palSlots[i] |= OBJ_SLOT_FREE;
    list->oamNodes =
        heap_new_array(OAM_NODE_COUNT * sizeof(struct OamNode), (routines >> 7) ^ 1, gHeapTagSpriteNodes, 0);
    sprite_routines_init(routines);
    oam_nodes_link(list->oamNodes, OAM_NODE_COUNT);
}

/* Gives every loaded sprite its affine matrices and its place in VRAM for this frame and adds its parts to
 * the OAM nodes. Sprites that look the same share both, if the list's mode says so. */
void sprites_draw(void)
{
    struct ObjListHead *list = &gObjLists;
    struct Sprite *obj = list->first;
    struct Sprite *earlier;
    u16 vramNext;
    u8 affineNext;
    struct OamNode *node;
    s32 sharesAffine;
    s32 sharesTiles;

    list->oamUsed = 0;
    gClearOamNodes(list->oamNodes, OAM_NODE_COUNT);
    if (obj != NULL)
    {
        vramNext = list->vramEnd;
        affineNext = list->firstAffine;
        node = list->oamNodes->next;
        do
        {
            if (obj->gfx.bits.loaded)
            {
                if (list->mode & LIST_SHARES_AFFINE)
                {
                    sharesAffine = 0;
                    earlier = list->first;
                    while (earlier != obj)
                    {
                        if (!earlier->flags.bits.hidden && earlier->banks.bits.bank == obj->banks.bits.bank &&
                            ANIM_SET_ID(earlier)->low == ANIM_SET_ID(obj)->low &&
                            ANIM_SET_ID(earlier)->high == ANIM_SET_ID(obj)->high &&
                            earlier->cell == obj->cell && earlier->scaleX == obj->scaleX &&
                            earlier->scaleY == obj->scaleY && earlier->stretchX == obj->stretchX &&
                            earlier->stretchY == obj->stretchY && earlier->rotation == obj->rotation &&
                            earlier->oam.bits.flipX == obj->oam.bits.flipX &&
                            earlier->oam.bits.flipY == obj->oam.bits.flipY)
                        {
                            sharesAffine = 1;
                            break;
                        }
                        earlier = earlier->next;
                        if (earlier == NULL)
                            break;
                    }
                    if (sharesAffine)
                    {
                        obj->oam.bits.affineSlot = earlier->oam.bits.affineSlot;
                        obj->gfx.bits.sharesAffine = 1;
                    }
                    else
                    {
                        obj->oam.bits.affineSlot = affineNext;
                        obj->gfx.bits.sharesAffine = 0;
                    }
                }
                else
                {
                    obj->oam.bits.affineSlot = affineNext;
                    obj->gfx.bits.sharesAffine = 0;
                }
                sharesTiles = 0;
                if (obj->tileMap != NULL)
                {
                    if (list->mode & LIST_SHARES_TILES)
                    {
                        earlier = list->first;
                        while (earlier != obj)
                        {
                            if (earlier->tileJob->state == UNPACK_DONE && !earlier->flags.bits.hidden &&
                                earlier->banks.bits.bank == obj->banks.bits.bank &&
                                earlier->tilesId == obj->tilesId && earlier->animSetId == obj->animSetId &&
                                earlier->cell == obj->cell)
                            {
                                sharesTiles = 1;
                                break;
                            }
                            earlier = earlier->next;
                            if (earlier == NULL)
                                break;
                        }
                        if (sharesTiles)
                        {
                            obj->vramOffset = earlier->vramOffset;
                            obj->gfx.bits.sharesTiles = 1;
                        }
                        else
                        {
                            obj->vramOffset = vramNext;
                            obj->gfx.bits.sharesTiles = 0;
                        }
                    }
                    else
                    {
                        obj->vramOffset = vramNext;
                        obj->gfx.bits.sharesTiles = 0;
                    }
                }
                node = sprite_draw(obj, node, &list->oamUsed);
                affineNext += obj->oam.bits.affineCount;
                if (obj->tileMap != NULL && !sharesTiles)
                    vramNext += obj->vramSize;
            }
            obj = obj->next;
        } while (obj != NULL);
        list->oamCur = node;
    }
}
