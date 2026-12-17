#ifndef GUARD_BATTLE_BATTLE_INLINE_H
#define GUARD_BATTLE_BATTLE_INLINE_H

#include "global.h"
#include "struct/world_obj.h"

/* The bit for the object's mode (mode76 bits 1-2), for the masks of busy modes. */
static inline u32 obj_mode_bit(struct WorldObj *obj)
{
    return 1 << (((u32)obj->mode76 << 29) >> 30);
}

#endif // GUARD_BATTLE_BATTLE_INLINE_H
