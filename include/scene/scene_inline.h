#ifndef GUARD_SCENE_SCENE_INLINE_H
#define GUARD_SCENE_SCENE_INLINE_H

#include "global.h"
#include "struct/sprite.h"

// Sets the sprite's mirror bit.
static inline void sprite_set_flip(struct Sprite *spr, u32 flag)
{
    spr->oam.bits.flipX = flag;
}

#endif // GUARD_SCENE_SCENE_INLINE_H
