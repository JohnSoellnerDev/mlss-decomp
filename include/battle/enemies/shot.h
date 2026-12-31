#ifndef GUARD_BATTLE_ENEMIES_SHOT_H
#define GUARD_BATTLE_ENEMIES_SHOT_H

#include "global.h"
#include "struct/actor.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "effect/battle_effects.h"
#include "math/spline_path.h"
#include "struct/map_units.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "battle/actor_inline.h"
#include "struct/spline_path.h"

/* What the shots of the enemies have in common */

/* The sprites of the shots that more than one of them has */
enum ShotSprite
{
    SPRITE_SOUL_RIGHT_HAND = 0x4031,
    SPRITE_SOUL_LEFT_HAND = 0x4032,
    SPRITE_SOUL_ARM_PART = 0x4033, /* the purple lumps arms and orbs are made of */

    SPRITE_PINK_SPIKES = 0x403D, /* the crest of a shock wave */
    SPRITE_KOOPALING_FIRE = 0x4040,
    SPRITE_ENERGY_BALL = 0x4059, /* its second action is the explosion */

    SPRITE_DRY_BONES_HEAD_AT_MARIO = 0x4062,
    SPRITE_DRY_BONES_HEAD_AT_LUIGI = 0x4063,
    SPRITE_HAMMER = 0x4138,
    SPRITE_NUMBER = 0x8031 /* action n shows the number n */
};

enum DryBonesHeadAction
{
    DRY_BONES_HEAD_SPINS = 0 /* 1: hit by a hero */
};

#endif /* GUARD_BATTLE_ENEMIES_SHOT_H */
