#ifndef GUARD_ACTOR_SLIDE_DROP_H
#define GUARD_ACTOR_SLIDE_DROP_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the Gunner Guy (fetches a cannon and fires it), the Chuck Guy (rams the hero or stabs it) and the
 * Bob-omb and Time Bob-omb. */

void gunner_guy_call_cannon(struct Actor *obj);
void gunner_guy_wait_cannon(struct Actor *obj);
void gunner_guy_mount(struct Actor *obj);
void gunner_guy_fire(struct Actor *obj);
void cannon_ball_fly(struct Actor *obj);
void cannon_bullet_fly(struct Actor *obj);
void cannon_roll_in(struct Actor *obj);
void gunner_guy_go_home(struct Actor *obj);
void gunner_guy_aim(struct Actor *obj);
void gunner_guy_arrive(struct Actor *obj);
u32 gunner_guy_fire_ball(struct Actor *obj);
u32 gunner_guy_fire_bullet(struct Actor *obj);
void gunner_guy_end(struct Actor *obj);
void gunner_guy_load(struct Actor *obj);
void cannon_roll_out(struct Actor *obj);
void gunner_guy_load_wait(struct Actor *obj);
void chuck_guy_hop_down(struct Actor *obj);
void chuck_guy_ram_run(struct Actor *obj);
void chuck_guy_ram_return(struct Actor *obj);
void chuck_guy_ram_end(struct Actor *obj);
void chuck_guy_arrive(struct Actor *obj);
u32 chuck_guy_stab(struct Actor *obj);
u32 chuck_guy_ram(struct Actor *obj);
void chuck_guy_wait(struct Actor *obj);
void chuck_guy_attack_start(struct Actor *obj);
void chuck_guy_set_off(struct Actor *obj);
s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 kind);
s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void chuck_guy_stab_run(struct Actor *obj);
void chuck_guy_ram_stop(struct Actor *obj);
void chuck_guy_stab_end(struct Actor *obj);
void bob_omb_hop_down(struct Actor *obj);
void bob_omb_set_off(struct Actor *obj);
void bob_omb_run(struct Actor *obj);
void bob_omb_explode(struct Actor *obj);
void bob_omb_stumble(struct Actor *obj);
s32 bob_omb_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void bob_omb_gone(struct Actor *obj);
void bob_omb_arrive(struct Actor *obj);
u32 time_bob_omb_run_and_explode(struct Actor *obj);
u32 bob_omb_run_and_explode(struct Actor *obj);
void bob_omb_stumble_end(struct Actor *obj);
void bob_omb_hop_up(struct Actor *obj);

#endif /* GUARD_ACTOR_SLIDE_DROP_H */
