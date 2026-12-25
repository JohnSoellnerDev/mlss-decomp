#ifndef GUARD_BATTLE_ENEMIES_MALIBUT_H
#define GUARD_BATTLE_ENEMIES_MALIBUT_H

#include "global.h"

struct Actor;

void malibut_bubble_blow(struct Actor *obj);
void malibut_bubble_fly(struct Actor *obj);
void malibut_toss_throw(struct Actor *obj);
void malibut_pillow_fly(struct Actor *shot);
s32 malibut_pillow_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);

void malibut_toss_end(struct Actor *obj);
s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void malibut_bubble_recover(struct Actor *obj);

u32 malibut_gesture(struct Actor *obj);
u32 malibut_breathe_in(struct Actor *obj);
u32 malibut_toss(struct Actor *obj);
u32 malibut_bubble_big(struct Actor *obj);
u32 malibut_bubble_small(struct Actor *obj);

void malibut_pillow_knocked_away(struct Actor *obj);
void malibut_toss_start(struct Actor *obj);
void malibut_gesture_start(struct Actor *obj);
void malibut_bubble_sink(struct Actor *obj);
void malibut_bubble_burst(struct Actor *obj);
void malibut_bubble_end(struct Actor *obj);
void malibut_bubble_ready(struct Actor *obj);
void malibut_bubble_start(struct Actor *obj);
void malibut_gesture_wait(struct Actor *obj);
void malibut_bubble_breathe_out(struct Actor *obj);
void malibut_breathe_in_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MALIBUT_H */
