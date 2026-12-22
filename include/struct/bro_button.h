#ifndef GUARD_STRUCT_BRO_BUTTON_H
#define GUARD_STRUCT_BRO_BUTTON_H

#include "global.h"

/* What the button of one bro does (Room.slots, FieldObjBro.slot): the action shown by its icon, the
 * actions its switch button goes through and the place in that list. */
struct BroButtonState
{
    u8 actionSet; /* enum BroActionSet: which of the lists is in use */
    u8 nextActionSet; /* set instead of actionSet while that is 1 or 2 */
    u8 action; /* enum BroButton: the chosen one; its icon is on the screen */
    u8 filler3;
    u16 key; /* A or B */
    u16 switchKey; /* R or L */
    s8 **actionLists[2]; /* [bro is behind][actionSet]: actions, ending in -1 */
    s8 listPos[2]; /* per list */
    s8 savedPos[2]; /* listPos to go back to, -1: none */
    s8 savedPosB[2]; /* the same, one level further back */
    u8 blockReasons
        : 7; /* why actions are impossible now; each action has its mask of them (gFrameMaskTable) */
    u8 blocked : 1; /* the button does nothing now; its icon shows that */
    u8 prevBlockReasons : 7; /* the same two on the frame before */
    u8 prevBlocked : 1;
};

#endif // GUARD_STRUCT_BRO_BUTTON_H
