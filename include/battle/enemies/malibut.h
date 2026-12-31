#ifndef GUARD_BATTLE_ENEMIES_MALIBUT_H
#define GUARD_BATTLE_ENEMIES_MALIBUT_H

#include "global.h"

struct Actor;

u32 malibut_gesture(struct Actor *obj);
u32 malibut_breathe_in(struct Actor *obj);
u32 malibut_toss(struct Actor *obj);
u32 malibut_bubble_big(struct Actor *obj);
u32 malibut_bubble_small(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MALIBUT_H */
