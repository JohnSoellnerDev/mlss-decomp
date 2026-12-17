#ifndef GUARD_SCENE_SPRITE_NODES_H
#define GUARD_SCENE_SPRITE_NODES_H

#include "global.h"

struct NodeCopy;
struct NodeListHead;
struct NodeRec;
struct RecordSource;

/* Sprite node list: copy of in-use nodes, sort, init and the object list pass. */

struct NodeCopy *iwram_routine_03006c53(struct NodeRec *head, struct NodeCopy *dst);
void sort_node_list(struct NodeListHead *list, struct NodeRec *stop);
void init_node_flags(struct NodeRec *first, s32 nodeCount);
void init_node_list(struct NodeRec *node, u32 count);
void fill_record_08f4(struct RecordSource *src);
void release_timers_0908(void *arg);
void init_obj_09a8(u16 a0, u8 a1, u8 a2, u8 a3);
void obj_list_pass_0a8c(void);

#endif /* GUARD_SCENE_SPRITE_NODES_H */
