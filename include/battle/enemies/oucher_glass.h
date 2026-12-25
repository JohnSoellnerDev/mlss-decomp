#ifndef GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H
#define GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H

#include "global.h"

struct Actor;

void oucher_glass_drop_raise(struct Actor *obj);
void oucher_glass_drop_release(struct Actor *obj);
void oucher_glass_fist_release(struct Actor *obj);
void glass_fist_rise(struct Actor *obj);

/* Forward declarations for states this file hands to each other before they are defined. */
s32 glass_fist_jumped_low(struct Actor *obj, struct Actor *partner, s32 face);

void glass_fist_end(struct Actor *obj);
void glass_fist_grow(struct Actor *obj);
s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void glass_drop_fall(struct Actor *obj);

void oucher_glass_fist_wait(struct Actor *obj);
void oucher_glass_drop_wait(struct Actor *obj);
s32 oucher_glass_fist(struct Actor *obj);
s32 oucher_glass_drop(struct Actor *obj);

s32 glass_fist_jumped_middle(struct Actor *obj, struct Actor *partner, s32 face);
void glass_fist_full(struct Actor *obj);
void glass_drop_burst(struct Actor *obj);
void oucher_glass_fist_start(struct Actor *obj);
void oucher_glass_drop_start(struct Actor *obj);
s32 glass_fist_jumped_high(struct Actor *obj, struct Actor *other, s32 face);
void oucher_glass_fist_raise(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H */
