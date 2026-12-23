#ifndef GUARD_BATTLE_BROS_PAIR_START_H
#define GUARD_BATTLE_BROS_PAIR_START_H

#include "global.h"
#include "battle/actor.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/world.h"

/* Starts a hero's attack: `self`, the hero whose turn it is, goes on with the state `next`. The hero's
 * jumpScale counts for the hits, both heroes get the target and the attack of `self`, and the speeds of the
 * three actors start fresh. */
#define START_HERO_ATTACK(self, next)                      \
    {                                                      \
        struct BroStats *stats = HERO_STATS((self)->part); \
        struct Actor *mario;                               \
        struct Actor *luigi;                               \
        struct Actor *target;                              \
        const struct Attack *attack;                       \
                                                           \
        (self)->part->damageScale = stats->jumpScale;      \
        mario = &gWorld->slots[SLOT_MARIO]->body;          \
        luigi = &gWorld->slots[SLOT_LUIGI]->body;          \
        target = (self)->target;                           \
        luigi->target = target;                            \
        mario->target = target;                            \
        attack = (self)->attack;                           \
        luigi->attack = attack;                            \
        mario->attack = attack;                            \
        target->savedState = NULL;                         \
        luigi->savedState = NULL;                          \
        mario->savedState = NULL;                          \
        target->motionSpeed = FIXED(1);                    \
        luigi->motionSpeed = FIXED(1);                     \
        mario->motionSpeed = FIXED(1);                     \
        (self)->state = next;                              \
        luigi->count = 0;                                  \
        mario->count = 0;                                  \
        heroes_draw_in_front(target);                      \
    }

#endif /* GUARD_BATTLE_BROS_PAIR_START_H */
