#ifndef GUARD_BATTLE_ENEMIES_MALIBUT_H
#define GUARD_BATTLE_ENEMIES_MALIBUT_H

#include "global.h"

struct Actor;

bool malibut_gesture(Actor *obj);
bool malibut_breathe_in(Actor *obj);
bool malibut_toss(Actor *obj);
bool malibut_bubble_big(Actor *obj);
bool malibut_bubble_small(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MALIBUT_H */
