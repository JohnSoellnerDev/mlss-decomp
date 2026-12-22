#ifndef GUARD_HERO_THUNDER_MOVES_H
#define GUARD_HERO_THUNDER_MOVES_H

#include "global.h"
#include "gfx/sprite_objects.h"
#include "hero/hero_moves.h"
#include "struct/sprite.h"

/* Shared by the two forms of Thunder Bros. (pair_tracked.c and object_states.c) */

enum ThunderSprite
{
    SPRITE_THUNDER_CHARGE = 0x2055, /* Luigi while he charges himself */
    SPRITE_THUNDER_LUIGI = 0x2066,
    SPRITE_THUNDER_SPARK = 0x208B,
    SPRITE_THUNDER_GLOW = 0x2095 /* around the charged Luigi, with the same actions as he */
};

/* The glow around Luigi (his child) plays the action, too. */
#define THUNDER_GLOW_PLAY(luigi, action)                                   \
    if ((luigi)->child != NULL)                                            \
    {                                                                      \
        sprite_set_action((luigi)->child, action, SPRITE_THUNDER_GLOW, 0); \
        (luigi)->child->sprite->flags.bits.mode = ANIM_LOOP;               \
    }

/* The charged Luigi plays an action once, or over and over. */
#define THUNDER_PLAY_ONCE(luigi, action)                 \
    HERO_PLAY_ONCE(luigi, action, SPRITE_THUNDER_LUIGI); \
    THUNDER_GLOW_PLAY(luigi, action)
#define THUNDER_PLAY_LOOP(luigi, action)                 \
    HERO_PLAY_LOOP(luigi, action, SPRITE_THUNDER_LUIGI); \
    THUNDER_GLOW_PLAY(luigi, action)

#endif // GUARD_HERO_THUNDER_MOVES_H
