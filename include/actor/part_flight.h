#ifndef GUARD_ACTOR_PART_FLIGHT_H
#define GUARD_ACTOR_PART_FLIGHT_H

#include "global.h"

struct Actor;
struct ShockWaveTask;

/* The attacks of the Piranha Bean and the Chomp Bro and the shock waves of Morton and Roy; at the top an attack
 * that nothing uses. */

u32 unused_dash(struct Actor *obj);
void unused_dash_approach(struct Actor *obj);
void unused_dash_arrive(struct Actor *obj);
void unused_dash_run(struct Actor *obj);
void unused_dash_go_home(struct Actor *part);
void unused_dash_end(struct Actor *obj);
void piranha_bean_spit_release(struct Actor *obj);
void piranha_bean_boomerang_release(struct Actor *obj);
void bean_ball_fly(struct Actor *shot);
void bean_boomerang_fly(struct Actor *shot);
void bean_boomerang_bounce(struct Actor *shot);
void bean_boomerang_return(struct Actor *part);
void bean_ball_bounce(struct Actor *obj);
void piranha_bean_boomerang_catch(struct Actor *obj);
void piranha_bean_boomerang_wait(struct Actor *obj);
void piranha_bean_spit_end(struct Actor *obj);
u32 piranha_bean_boomerang(struct Actor *obj);
u32 piranha_bean_spit(struct Actor *obj);
void piranha_bean_boomerang_start(struct Actor *obj);
void piranha_bean_spit_start(struct Actor *obj);
void piranha_bean_boomerang_chew(struct Actor *obj);
void piranha_bean_spit_aim(struct Actor *obj);
void piranha_bean_boomerang_chewing(struct Actor *obj);
void piranha_bean_spit_aiming(struct Actor *obj);
void chomp_bro_throw_whirl(struct Actor *obj);
void chomp_bro_throw_release(struct Actor *obj);
void thrown_chomp_fly(struct Actor *obj);
s32 thrown_chomp_hit(struct Actor *obj, struct Actor *partner, s32 kind);
void thrown_chomp_return(struct Actor *part);
void chomp_bro_throw_mourn(struct Actor *obj);
void chomp_bro_throw_catch(struct Actor *owner);
void chomp_bro_throw_released(struct Actor *obj);
u32 chomp_bro_throw(struct Actor *obj);
void thrown_chomp_deflected(struct Actor *obj);
void chomp_bro_throw_wait(struct Actor *obj);
void chomp_bro_throw_start(struct Actor *obj);
void chomp_bro_throw_approach(struct Actor *obj);
void chomp_bro_throw_take_aim(struct Actor *obj);
void roy_quake_fall(struct Actor *obj);
void shock_wave_tile_task(struct ShockWaveTask *task);
void roy_quake_send_waves(struct Actor *obj);
void shock_wave_spread(struct Actor *obj);
void unused_roy_quake_end(struct Actor *obj);
void roy_quake_landed(struct Actor *obj);
void roy_quake_next_spin(struct Actor *obj);
void roy_quake_spin(struct Actor *obj);
void roy_quake_rise(struct Actor *obj);
void roy_quake_jump(struct Actor *obj);
void roy_quake_crouch(struct Actor *obj);
void roy_quake_approach(struct Actor *obj);
u32 roy_quake(struct Actor *obj);

#endif /* GUARD_ACTOR_PART_FLIGHT_H */
