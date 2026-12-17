#ifndef GUARD_SCENE_SCENE_INLINE_H
#define GUARD_SCENE_SCENE_INLINE_H

#include "global.h"
#include "struct/spr_bits11.h"

// Sets the mirror bit (bit 6 of the sprite byte at +0x11).
static inline void spr_set_b6(u8 *spr, u32 flag)
{
    ((struct SprBits11 *)(spr + 0x11))->b6 = flag;
}

#endif // GUARD_SCENE_SCENE_INLINE_H
