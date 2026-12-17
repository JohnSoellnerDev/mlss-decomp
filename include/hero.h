#ifndef GUARD_HERO_H
#define GUARD_HERO_H

#include "global.h"
#include "struct/cc_bits.h"
#include "struct/hero_data_flag_bits.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_sprite_bits.h"
#include "struct/sprite_mirror_byte.h"
#include "struct/hero_body.h"
#include "struct/hero_sprite.h"
#include "struct/hero.h"
#include "struct/hero_data.h"
#include "struct/world.h"

/* An entry of World.sprites */
struct HeroSpriteLink
{
    struct HeroSpriteLink *next;
    u8 filler4[0x08 - 0x04];
    struct HeroSprite *sprite;
};

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroSprite.flags bit: the current animation has finished. */
#define SPRITE_FLAG_ANIM_DONE 0x08

/* HeroBody.flags bit: the body's motion/progress step has finished. */
#define HERO_FLAG_PROGRESS_DONE 0x20

extern struct World *gWorld;

#endif // GUARD_HERO_H
