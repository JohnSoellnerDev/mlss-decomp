#ifndef GUARD_BATTLE_ENEMIES_MALIBUT_H
#define GUARD_BATTLE_ENEMIES_MALIBUT_H

#include "global.h"

struct Actor;

u32 malibut_gesture(Actor *obj);
u32 malibut_breathe_in(Actor *obj);
u32 malibut_toss(Actor *obj);
u32 malibut_bubble_big(Actor *obj);
u32 malibut_bubble_small(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MALIBUT_H */
