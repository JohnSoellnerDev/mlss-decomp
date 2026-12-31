#ifndef GUARD_STRUCT_OBJ_LIST_HEAD_H
#define GUARD_STRUCT_OBJ_LIST_HEAD_H

#include "global.h"

#define OAM_NODE_UNUSED 1   /* OamNode.attr3 */
#define OAM_NODE_COUNT  130 /* a head, the 128 entries of the OAM and an end */

/* One entry of the OAM list built each frame (the nodes of the object list's buffer, next free
 * one at gActiveObjList->oamCur): the OBJ attributes, a sort key, and the neighbours in its ring. */
struct OamNode
{
    u16 attr0; /* OBJ attribute 0: screen y (low 8 bits), shape and modes */
    u16 attr1; /* OBJ attribute 1: screen x (low 9 bits), flips or matrix, size */
    u16 attr2; /* OBJ attribute 2: palette, priority and tile */
    u16 attr3; /* 0: the node goes to the OAM, OAM_NODE_UNUSED: it does not */

    union
    {
        u32 key; /* they are sorted by */

        struct
        {
            u32 depth : 30;
            u32 prio  : 2;
        } keyBits;
    };

    struct OamNode *prev;
    struct OamNode *next;
};

/* The record of a block of the sprite heap. The heap grows downwards: the payload lies below its record, and
 * right below the payload is the record of the next block. */
struct BlockRec
{
    struct BlockRec *prev; /* the block above */
    struct BlockRec *next; /* the block below */
    u32 size;              /* record + payload bytes */
    u8 kind;               /* BLOCK_* */
    u8 sub;                /* bank the block belongs to */
    u16 id;                /* record index within that bank */
};

/* What an OBJ palette holds (ObjListHead.palSlots): the number of a palette and its bank */
#define OBJ_SLOT_FREE      0xFFFF
#define PAL_SLOT_LENT      0x1FFF /* to place_layer_tile */
#define PAL_SLOT_AUTO_FREE 0x4000 /* free again after the last sprite that uses it */
#define PAL_SLOT_OWN       0x8000 /* one sprite's own */

/* BlockRec.kind */
#define BLOCK_FREE     0
#define BLOCK_SPRITE   1
#define BLOCK_TILES    2 /* a struct UnpackJob and the tiles it unpacks */
#define BLOCK_TILE_MAP 3 /* Sprite.tileMap */

/* ObjListHead.mode */
#define LIST_SHARES_TILES       1 /* sprites with the same picture use the same tiles in VRAM */
#define LIST_SHARES_AFFINE      2 /* and the same affine matrix */
#define LIST_NO_BRIGHT_PALETTES 4 /* also not on the Game Boy Player */

/* The list of the sprites: its objects and blocks, palette and tile slots, and the OAM node buffer the sprite
 * routines sort and emit each frame. */
struct ObjListHead
{
    u8 mode;
    u8 count;
    u8 oamUsed; /* OAM nodes linked in this frame (sorted when not 0) */
    u8 initialPalette;
    u8 firstPalette; /* the ones below are not for sprites */
    u8 initialAffine;
    u8 firstAffine; /* the same for affine matrices */
    u8 filler7;

    u16 vramEnd; /* OBJ VRAM from here on is filled anew each frame */
    u16 initialVramEnd;
    u16 palSlots[16]; /* what each OBJ palette holds */

    struct BlockRec *firstBlock;
    struct Sprite *first;
    struct Sprite *last;
    struct OamNode *oamCur;   /* the next OAM node to fill this frame */
    struct OamNode *oamNodes; /* OAM_NODE_COUNT of them; the first stays the head, the last the end */
};

/* It has a fixed place at the end of EWRAM; the sprite heap lies below it. */
#define gObjLists (*(struct ObjListHead *)0x0203FFB8)
extern struct ObjListHead *gActiveObjList; /* gObjLists between sprites_init and sprites_free */

#endif /* GUARD_STRUCT_OBJ_LIST_HEAD_H */
