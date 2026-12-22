#ifndef GUARD_ACTOR_FLOAT_PARTS_H
#define GUARD_ACTOR_FLOAT_PARTS_H

#include "global.h"

struct Actor;

/* Attacks of Mecha-Blooper (launches the parts it is made of as Bullet Bills), Clumph (hits the ground, which
 * sends out a half ring of dust) and Jojora (freezes the heroes). */

void mecha_blooper_add_parts(struct Actor *obj);
void mecha_blooper_launch_part(struct Actor *obj);
void bullet_bill_get_ready(struct Actor *obj);
void bullet_bill_launched(struct Actor *obj);
void mecha_blooper_rebuild_start(struct Actor *obj);
u32 mecha_blooper_rebuild(struct Actor *obj);
void bullet_bill_rise(struct Actor *obj);
void mecha_blooper_launch_end(struct Actor *obj);
u32 mecha_blooper_launch(struct Actor *obj);
u32 bullet_bill_launch(struct Actor *obj);
void mecha_blooper_init(struct Actor *obj);
void mecha_blooper_grow_parts(struct Actor *obj);
void mecha_blooper_launch_start(struct Actor *obj);
void mecha_blooper_set_up(struct Actor *obj);
void mecha_blooper_rebuild_end(struct Actor *obj);
void clumph_quake_hit(struct Actor *obj);
void quake_dust_spread(struct Actor *obj);
void clumph_slow_quake_hit(struct Actor *obj);
void slow_quake_dust_spread(struct Actor *obj);
void clumph_slow_quake_end(struct Actor *obj);
s32 clumph_slow_quake(struct Actor *obj);
void clumph_quake_end(struct Actor *obj);
s32 clumph_quake(struct Actor *obj);
void clumph_init(struct Actor *obj);
void clumph_slow_quake_start(struct Actor *obj);
void clumph_quake_start(struct Actor *obj);
void clumph_add_club(struct Actor *obj);
void clumph_slow_quake_raise(struct Actor *obj);
void clumph_quake_raise(struct Actor *obj);
void clumph_slow_quake_wait(struct Actor *obj);
void clumph_quake_wait(struct Actor *obj);
void jojora_breath_walk(struct Actor *obj);
void jojora_breath_blow(struct Actor *obj);
void jojora_breath_end(struct Actor *obj);
void ice_block_grow(struct Actor *obj);
void ice_block_land(struct Actor *obj);
void jojora_breath_inhale(struct Actor *obj);
u32 jojora_breath(struct Actor *obj);

#endif /* GUARD_ACTOR_FLOAT_PARTS_H */
