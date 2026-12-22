#ifndef GUARD_SCENE_SPRITE_NODES_H
#define GUARD_SCENE_SPRITE_NODES_H

#include "global.h"
#include "globals.h"
#include "struct/obj_list_head.h"

struct OamSlot;
struct Sprite;

/* Sprite node list: copy of in-use nodes, sort, init and the object list pass. */

struct OamSlot *iwram_routine_03006c53(struct OamNode *head, struct OamSlot *dst);
void sort_node_list(struct OamNode *list, struct OamNode *stop);
void init_node_flags(struct OamNode *first, s32 nodeCount);
void init_node_list(struct OamNode *node, u32 count);
void fill_record_08f4(struct Sprite *src);
void release_timers_0908(void);
void init_obj_09a8(u16 a0, u8 a1, u8 a2, u8 a3);
void obj_list_pass_0a8c(void);

/* Sorts the OAM nodes of this frame by their key. */
#define SORT_OAM_NODES() gSpriteSortRoutine(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1))

/* Sorts the OAM nodes of this frame and writes them to the OAM entries from oam on, which moves behind them. */
#define WRITE_OAM_NODES(oam)                                   \
    {                                                          \
        SORT_OAM_NODES();                                      \
        (oam) = gSpriteEmitRoutine(gObjLists.oamNodes, (oam)); \
    }

#endif /* GUARD_SCENE_SPRITE_NODES_H */
