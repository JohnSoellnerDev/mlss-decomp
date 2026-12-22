#ifndef GUARD_BATTLE_BATTLE_INLINE_H
#define GUARD_BATTLE_BATTLE_INLINE_H

#include "global.h"
#include "struct/actor.h"

/* The bit for the object's mode (mode76 bits 1-2), for the masks of busy modes. */
static inline u32 obj_mode_bit(struct Actor *obj)
{
    return 1 << (((u32)obj->mode.byte << 29) >> 30);
}

#endif // GUARD_BATTLE_BATTLE_INLINE_H
