#ifndef GUARD_STRUCT_OBJ_LIST_HEAD_H
#define GUARD_STRUCT_OBJ_LIST_HEAD_H

#include "global.h"

#define OAM_NODE_UNUSED 1 /* OamNode.attr3 */
#define OAM_NODE_COUNT 130 /* a head, the 128 entries of the OAM and an end */

/* One entry of the OAM list built each frame (the nodes of the object list's buffer, next free
 * one at gModelCtx->oamCur): the OBJ attributes, a sort key, and the neighbours in its ring. */
struct OamNode
{
    u16 attr0; /* OBJ attribute 0: screen y (low 8 bits), shape and modes */
    u16 attr1; /* OBJ attribute 1: screen x (low 9 bits), flips or matrix, size */
    u16 attr2; /* OBJ attribute 2: palette, priority and tile */
    u16 attr3; /* 0: the node goes to the OAM, OAM_NODE_UNUSED: it does not */
    u32 key;   /* sort key (depth) */
    struct OamNode *prev;
    struct OamNode *next;
};

/* Header in front of every block of the heap; the block's payload starts 0x10 bytes in. */
struct BlockRec
{
    struct BlockRec *prev; /* previous block in address order */
    struct BlockRec *next; /* next block in address order */
    u32 size; /* header + payload bytes */
    u8 kind; /* BLOCK_* */
    u8 sub; /* bank the block belongs to */
    u16 id; /* record index within that bank */
};

/* BlockRec.kind */
#define BLOCK_FREE 0
#define BLOCK_SPRITE 1
#define BLOCK_TILES 2 /* a struct UnpackJob and the tiles it unpacks */
#define BLOCK_TILE_MAP 3 /* Sprite.tileMap */

struct OamNode;

/* The sprite object list (gObjLists, at the end of EWRAM): its objects and blocks, palette and
   tile slots, and the OAM node buffer the sprite routines sort and emit each frame. */
struct ObjListHead
{
    u8 mode;
    u8 count;
    u8 oamUsed;             /* OAM nodes linked in this frame (sorted when not 0) */
    u8 initialPalette;
    u8 firstPalette;
    u8 initialAffine;
    u8 firstAffine;
    u8 filler7;
    u16 vramEnd;
    u16 initialVramEnd;
    u16 palSlots[16];       /* what each OBJ palette holds: 0xFFFF free, 0x1FFF lent to place_layer_tile */
    struct BlockRec *firstBlock;
    struct Sprite *first;
    struct Sprite *last;
    struct OamNode *oamCur; /* the next OAM node to fill this frame */
    struct OamNode *oamNodes; /* OAM_NODE_COUNT of them; the first stays the head, the last the end */
};

/* gObjLists where the code has its address as a number */
#define OBJ_LISTS ((struct ObjListHead *)0x0203FFB8)

#endif // GUARD_STRUCT_OBJ_LIST_HEAD_H
