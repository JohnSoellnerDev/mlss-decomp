#ifndef GUARD_ACTOR_COMPANION_JUMP_LAND_H
#define GUARD_ACTOR_COMPANION_JUMP_LAND_H

#include "global.h"

struct Actor;

/* Attacks of Fawful (hangs a block over each hero, which keeps them from jumping, and sweeps a laser over the
 * ground after a countdown), Dry Bones (throws its head, which comes back) and the Koopalings (fireballs that
 * can be hit back). */

void fawful_laser_add_blocks(struct Actor *obj);
void fawful_laser_add_clock(struct Actor *obj);
void fawful_laser_count_down(struct Actor *obj);
void fawful_laser_shoot(struct Actor *obj);
void laser_block_start(struct Actor *obj);
void laser_block_come_down(struct Actor *obj);
void laser_block_hover(struct Actor *obj);
s32 laser_block_touch(struct Actor *obj, struct Actor *hitter, s32 kind);
void sweep_laser_grow(struct Actor *obj);
void sweep_laser_sweep(struct Actor *obj);
void sweep_laser_stretch(struct Actor *obj);
void sweep_laser_fade(struct Actor *obj);
void sweep_laser_wait(struct Actor *obj);
void laser_block_leave(struct Actor *obj);
void fawful_laser_watch(struct Actor *obj);
s32 fawful_laser(struct Actor *obj);
void fawful_laser_end(struct Actor *obj);
void dry_bones_toss_head_approach(struct Actor *obj);
void dry_bones_toss_head_release(struct Actor *obj);
void thrown_head_fly(struct Actor *obj);
s32 thrown_head_hit_by_jump(struct Actor *target, struct Actor *attacker, s32 kind);
s32 thrown_head_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
void thrown_head_wait(struct Actor *obj);
void thrown_head_return(struct Actor *obj);
void thrown_head_stop(struct Actor *obj);
void dry_bones_toss_head_end(struct Actor *obj);
void dry_bones_toss_head_aim(struct Actor *obj);
s32 dry_bones_toss_head(struct Actor *obj);
void dry_bones_toss_head_swing(struct Actor *obj);
void koopaling_fireball_raise_wand(struct Actor *obj);
void koopaling_fireball_charge(struct Actor *obj);
void koopaling_fireball_charging(struct Actor *obj);
void koopaling_fireball_shoot(struct Actor *obj);
void wand_fireball_start(struct Actor *obj);
void wand_fireball_fly_back(struct Actor *obj);
void wand_fireball_wait(struct Actor *obj);
void wand_fireball_fly(struct Actor *obj);
s32 wand_fireball_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
s32 wand_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void koopaling_fireball_end(struct Actor *obj);
s32 koopaling_fireball(struct Actor *obj);
void wand_fireball_turn_back(struct Actor *obj);

#endif /* GUARD_ACTOR_COMPANION_JUMP_LAND_H */
