#ifndef GUARD_HERO_PAIR_START_H
#define GUARD_HERO_PAIR_START_H

#include "global.h"
#include "globals.h"
#include "gfx/sprite_objects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/party.h"
#include "struct/world.h"

/* Starts a bros move: `obj`, the body of the hero whose turn it is, goes on with the state `next`. The hero's
 * jumpScale counts for the hits, both heroes get obj's owner and attack, and the paths and speeds of the three
 * bodies start fresh. */
#define START_HERO_ATTACK(obj, next)                      \
    {                                                     \
        struct BroStats *stats = HERO_STATS((obj)->part); \
        struct Actor *heroA;                              \
        struct Actor *heroB;                              \
        struct Actor *partner;                            \
        const struct Attack *attack;                      \
                                                          \
        (obj)->part->damageScale = stats->jumpScale;      \
        heroA = &gWorld->slots[SLOT_MARIO]->body;         \
        heroB = &gWorld->slots[SLOT_LUIGI]->body;         \
        partner = (obj)->target;                          \
        heroB->target = partner;                          \
        heroA->target = partner;                          \
        attack = (obj)->attack;                           \
        heroB->attack = attack;                           \
        heroA->attack = attack;                           \
        partner->savedState = NULL;                       \
        heroB->savedState = NULL;                         \
        heroA->savedState = NULL;                         \
        partner->motionSpeed = 0x100;                     \
        heroB->motionSpeed = 0x100;                       \
        heroA->motionSpeed = 0x100;                       \
        (obj)->state = next;                              \
        heroB->count = 0;                                 \
        heroA->count = 0;                                 \
        heroes_draw_in_front(partner);                    \
    }

#endif /* GUARD_HERO_PAIR_START_H */
