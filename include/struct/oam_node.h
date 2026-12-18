#ifndef GUARD_STRUCT_OAM_NODE_H
#define GUARD_STRUCT_OAM_NODE_H

#include "global.h"

/* One entry of the OAM list built each frame (the 0x82 nodes of the object list's buffer, next free
 * one at gModelCtx->oamCur): the OBJ attributes, a sort key, and the neighbours in its ring. */
struct OamNode
{
    u16 attr0; /* OBJ attribute 0: screen y (low 8 bits), shape and modes */
    s16 attr1; /* OBJ attribute 1: screen x (low 9 bits), flips or matrix, size */
    u16 attr2; /* OBJ attribute 2: palette, priority and tile */
    u16 attr3; /* the affine parameter slot of the OAM entry */
    u32 key;   /* sort key (depth) */
    struct OamNode *prev;
    struct OamNode *next;
};

#endif // GUARD_STRUCT_OAM_NODE_H
