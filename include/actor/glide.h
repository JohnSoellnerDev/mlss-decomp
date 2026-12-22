#ifndef GUARD_ACTOR_GLIDE_H
#define GUARD_ACTOR_GLIDE_H

#include "global.h"

struct Actor;

/* Attacks of the Eeker (lobs drops at the hero, or lunges at it) and the Mecha-Chomp (shoots its head out on a
 * chain). */

void eeker_lob_approach(struct Actor *obj);
void eeker_lob_charge(struct Actor *obj);
void eeker_lob_charge_on(struct Actor *obj);
void eeker_lob_step_back(struct Actor *obj);
void eeker_spawn_drop(struct Actor *obj);
void eeker_hit_wait(struct Actor *obj);
void eeker_drop_fly(struct Actor *obj);
void eeker_lunge_approach(struct Actor *obj);
void eeker_lunge_arrive(struct Actor *obj);
s32 eeker_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 eeker_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void eeker_lob_ready(struct Actor *obj);
void eeker_lob_arrive(struct Actor *obj);
s32 eeker_lunge(struct Actor *obj);
s32 eeker_lob(struct Actor *obj);
void eeker_lunge_threaten(struct Actor *obj);
void eeker_lunge_start(struct Actor *obj);
void eeker_lob_aim(struct Actor *obj);
void eeker_lob_start(struct Actor *obj);
void eeker_lunge_threaten_on(struct Actor *obj);
void eeker_lob_throw(struct Actor *obj);
void eeker_lunge_strike(struct Actor *obj);
void eeker_lob_next(struct Actor *obj);
void eeker_lunge_hit(struct Actor *obj);
void eeker_lob_done(struct Actor *obj);
void eeker_lob_wait_next(struct Actor *obj);
void eeker_lunge_end(struct Actor *obj);
void eeker_lob_wait_drops(struct Actor *obj);
void mecha_chomp_launch_approach(struct Actor *obj);
void mecha_chomp_launch_shoot(struct Actor *obj);
void chomp_head_fly(struct Actor *obj);
void chomp_head_wait(struct Actor *obj);
void chomp_chain_follow(struct Actor *obj);
s32 chomp_head_hit_by_jump(struct Actor *obj, struct Actor *owner, s32 kind);
void chomp_chain_set_end(struct Actor *obj, s32 x, s32 y, s32 h);
void chomp_head_return(struct Actor *obj);
void chomp_head_arrive(struct Actor *obj);
void mecha_chomp_launch_wait(struct Actor *obj);
void mecha_chomp_launch_arrive(struct Actor *obj);
s32 mecha_chomp_launch_feint(struct Actor *obj);
s32 mecha_chomp_launch(struct Actor *obj);
void mecha_chomp_init(struct Actor *obj);
void mecha_chomp_launch_go_home(struct Actor *obj);
void mecha_chomp_launch_open(struct Actor *obj);
void mecha_chomp_launch_start(struct Actor *obj);
void mecha_chomp_add_part(struct Actor *obj);
void mecha_chomp_launch_end(struct Actor *obj);

#endif /* GUARD_ACTOR_GLIDE_H */
