#ifndef GUARD_STRUCT_SUB_ANIM_H
#define GUARD_STRUCT_SUB_ANIM_H

#include "global.h"

/* SubObjA.anim368. */
struct SubAnim
{
    u8 state;
    u8 nextState; /* set instead of state while state is 1 or 2 */
    u8 filler2[0x10 - 0x2];
    s8 unk10;
    u8 filler11;
    s8 unk12;
    u8 filler13;
    s8 unk14;
};

#endif // GUARD_STRUCT_SUB_ANIM_H
