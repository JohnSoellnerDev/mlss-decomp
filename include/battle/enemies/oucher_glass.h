#ifndef GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H
#define GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H

#include "global.h"

struct Actor;

void oucher_glass_drop_raise(struct Actor *obj);
void oucher_glass_drop_release(struct Actor *obj);
void oucher_glass_spout_release(struct Actor *obj);
void glass_spout_rise(struct Actor *obj);
/* Forward declarations for states this file hands to each other before they are defined. */
s32 glass_spout_jumped_low(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_spout_end(struct Actor *obj);
void glass_spout_grow(struct Actor *obj);
s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_drop_fall(struct Actor *obj);
void oucher_glass_spout_wait(struct Actor *obj);
void oucher_glass_drop_wait(struct Actor *obj);
s32 oucher_glass_spout(struct Actor *obj);
s32 oucher_glass_drop(struct Actor *obj);
s32 glass_spout_jumped_middle(struct Actor *obj, struct Actor *partner, s32 kind);
void glass_spout_full(struct Actor *obj);
void glass_drop_burst(struct Actor *obj);
void oucher_glass_spout_start(struct Actor *obj);
void oucher_glass_drop_start(struct Actor *obj);
s32 glass_spout_jumped_high(struct Actor *obj, struct Actor *other, s32 kind);
void oucher_glass_spout_raise(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_OUCHER_GLASS_H */
