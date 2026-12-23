#ifndef GUARD_SCENE_SPRITE_NODES_H
#define GUARD_SCENE_SPRITE_NODES_H

#include "global.h"
#include "gfx/sprite_parts.h"
#include "struct/obj_list_head.h"

struct OamSlot;
struct Sprite;

/* The sprite list: the nodes that sort the OAM entries of a frame, setting up the sprite code, and drawing
 * all sprites. */

struct OamSlot *oam_nodes_write(struct OamNode *head, struct OamSlot *dst);
void oam_nodes_sort(struct OamNode *list, struct OamNode *stop);
void oam_nodes_clear(struct OamNode *first, s32 nodeCount);
void oam_nodes_link(struct OamNode *node, u32 count);
void sprite_init_unpack_job(struct Sprite *src);
void sprite_routines_free(void);
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines);
void sprites_draw(void);

/* Sorts the OAM nodes of this frame by their key. */
#define SORT_OAM_NODES() gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1))

/* Sorts the OAM nodes of this frame and writes them to the OAM entries from oam on, which moves behind them. */
#define WRITE_OAM_NODES(oam)                               \
    {                                                      \
        SORT_OAM_NODES();                                  \
        (oam) = gWriteOamNodes(gObjLists.oamNodes, (oam)); \
    }

#endif /* GUARD_SCENE_SPRITE_NODES_H */
