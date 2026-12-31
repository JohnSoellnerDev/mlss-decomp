#ifndef GUARD_BATTLE_ACTOR_INLINE_H
#define GUARD_BATTLE_ACTOR_INLINE_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/party.h"
#include "struct/task.h"
#include "struct/world.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "effect/battle_effects.h"

/* Damage of a counter hit: half a plain attack's, times mult (8.8) when that is above 1.0; at least 1. */
inline s32 counter_damage(struct Actor *attacker, struct Actor *target, s32 mult)
{
    s32 attack = attacker->part->pow;
    u16 attackScale = attacker->part->powScale;
    s32 defense = target->part->def;
    u16 defenseScale = target->part->defScale;
    s32 damage;

    damage = attack * FIXED(0.4);
    damage = damage * attackScale / 256 - defenseScale * FIXED(0.2) * defense / 256;
    damage /= 2;

    if (mult > FIXED(1))
    {
        damage *= mult;
        damage /= 256 * 256;
    }
    else
    {
        damage /= 256;
    }

    if (damage <= 1)
        damage = 1;
    return damage;
}

/* The end of a walk or jump: x and y count from the corner of the screen */
inline void path_set_end_on_screen(struct Actor *obj, s32 x, s32 y, s32 z)
{
    path_set_end(obj, gWorld->battleMap->camera_x() + x, gWorld->battleMap->camera_y() + y, z, -1);
}

#endif /* GUARD_BATTLE_ACTOR_INLINE_H */
