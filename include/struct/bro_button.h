#ifndef GUARD_STRUCT_BRO_BUTTON_H
#define GUARD_STRUCT_BRO_BUTTON_H

#include "global.h"

/* What a bro cannot do now (BroButtonState.blockReasons). The combos are what both do together: the high and
 * the spin jump, the hammer or the hand of the one behind on the one in front. */
enum BroBlock
{
    BLOCK_JUMP = 1,
    BLOCK_HAMMER = 2,
    BLOCK_HAND = 4,
    BLOCK_BACK_JUMP = 8, /* the jump of the one behind */
    BLOCK_JUMP_COMBO = 0x10,
    BLOCK_HAMMER_COMBO = 0x20,
    BLOCK_HAND_COMBO = 0x40,
    BLOCK_ALL = 0x7F
};

/* What the button of one bro does (FieldObjBro.button): the action shown by its icon, the
 * actions its switch button goes through and the place in that list. */
struct BroButtonState
{
    u8 actionSet;     /* enum BroActionSet: which of the lists is in use */
    u8 nextActionSet; /* set instead of actionSet while that is 1 or 2 */
    u8 action;        /* enum BroButton: the chosen one; its icon is on the screen */
    u8 filler3;

    u16 key;             /* A or B */
    u16 switchKey;       /* R or L */
    s8 **actionLists[2]; /* [bro is behind][actionSet]: actions, ending in -1 */
    s8 listPos[2];       /* per list */
    s8 savedPos[2];      /* listPos to go back to, -1: none */
    s8 savedPosB[2];     /* the same, one level further back */

    u8 blockReasons     : 7; /* enum BroBlock; which of them count for an action: gButtonBlockMasks */
    u8 blocked          : 1; /* the button does nothing now; its icon shows that */
    u8 prevBlockReasons : 7; /* the same two on the frame before */
    u8 prevBlocked      : 1;
};

/* Where the icon of the bro's button is among the tiles of the sprites, and the cross over it */
#define BUTTON_ICON_TILES(bro)  OBJ_TILES(110 + (bro)->index * 32)
#define BUTTON_CROSS_TILES(bro) OBJ_TILES(126 + (bro)->index * 32)

/* The cross among the tiles of all icons */
#define BUTTON_CROSS(icons) ((icons)->dst + 136 * TILE_SIZE_4BPP)

#endif /* GUARD_STRUCT_BRO_BUTTON_H */
