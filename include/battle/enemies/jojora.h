#ifndef GUARD_BATTLE_ENEMIES_JOJORA_H
#define GUARD_BATTLE_ENEMIES_JOJORA_H

#include "global.h"

struct Actor;

enum JojoraAction
{
    JOJORA_FLOATS_TO_HERO = 3,
    JOJORA_LOWERS_WAND = 4,
    JOJORA_WAND_GLOWS = 5,
    JOJORA_LIFTS_WAND = 6, /* the ice comes out of the ground */
    JOJORA_FLOATS_HOME = 7,
    JOJORA_FLOATS_TO_HEROES = 8, /* to breathe on both of them */
    JOJORA_WHIRLS_WAND = 9,
    JOJORA_HOLDS_UP_WAND = 10, /* it glows */
    JOJORA_FLOATS_BACK = 11
};

bool jojora_breath(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_JOJORA_H */
