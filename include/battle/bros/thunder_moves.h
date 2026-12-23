#ifndef GUARD_BATTLE_BROS_THUNDER_MOVES_H
#define GUARD_BATTLE_BROS_THUNDER_MOVES_H

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/bros/hero_moves.h"
#include "struct/sprite.h"

/* Shared by the two forms of Thunder Bros. (thunder_bros.c and thunder_bros.c) */

/* The glow around Luigi (his child) plays the action, too. */
#define THUNDER_GLOW_PLAY(luigi, action)                                   \
    if ((luigi)->child != NULL)                                            \
    {                                                                      \
        sprite_set_action((luigi)->child, action, SPRITE_THUNDER_GLOW, 0); \
        (luigi)->child->sprite->flags.bits.mode = ANIM_LOOP;               \
    }

/* The charged Luigi plays an action once, or over and over. */
#define THUNDER_PLAY_ONCE(luigi, action)                 \
    HERO_PLAY_ONCE(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)
#define THUNDER_PLAY_LOOP(luigi, action)                 \
    HERO_PLAY_LOOP(luigi, action, SPRITE_LUIGI_THUNDER); \
    THUNDER_GLOW_PLAY(luigi, action)

#endif // GUARD_BATTLE_BROS_THUNDER_MOVES_H
