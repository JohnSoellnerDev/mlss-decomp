#ifndef GUARD_ACTOR_CHAIN_H
#define GUARD_ACTOR_CHAIN_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of the Anuboo (a beam), the Starkiss (blows a kiss along a curved path) and the two fish that hide in
 * the sand ("????": the Sand Cheep leaps, the Sharkbone bites). */

void anuboo_beam_shoot(struct Actor *obj);
s32 anuboo_beam_place(struct Actor *obj);
void anuboo_beam_grow(struct Actor *obj);
void anuboo_beam_shrink(struct Actor *obj);
void anuboo_beam_hit(struct Actor *obj);
void anuboo_beam_wait(struct Actor *obj);
u32 anuboo_beam(struct Actor *obj);
u32 anuboo_beam_series(struct Actor *obj);
void anuboo_beam_end(struct Actor *obj);
void anuboo_beam_again(struct Actor *obj);
void anuboo_beam_charge(struct Actor *obj);
void anuboo_beam_start(struct Actor *obj);
void anuboo_beam_series_start(struct Actor *obj);
void anuboo_beam_series_walk(struct Actor *obj);
void anuboo_beam_series_arrive(struct Actor *obj);
void anuboo_beam_series_point(struct Actor *obj);
void anuboo_beam_series_ready(struct Actor *obj);
void starkiss_kiss_blow(struct Actor *obj);
void kiss_start(struct Actor *obj);
void kiss_fly(struct Actor *obj);
s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void starkiss_kiss_end(struct Actor *obj);
u32 starkiss_kiss(struct Actor *obj);
void kiss_burst(struct Actor *obj);
void kiss_burst_on_hero(struct Actor *obj);
void starkiss_kiss_start(struct Actor *obj);
void starkiss_kiss_walk(struct Actor *obj);
void starkiss_kiss_show_hero(struct Actor *obj);
void starkiss_kiss_pucker(struct Actor *obj);
void sand_fish_approach(struct Actor *obj);
void sand_fish_emerge(struct Actor *obj);
void sand_cheep_leap_fly(struct Actor *obj);
s32 sand_cheep_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void sharkbone_bite_open(struct Actor *obj);
void sand_cheep_leap_land(struct Actor *obj);
void sand_fish_arrive(struct Actor *obj);
u32 sharkbone_bite(struct Actor *obj);
u32 sand_cheep_leap(struct Actor *obj);
void sand_cheep_hit_wait(struct Actor *obj);
void sharkbone_bite_snap(struct Actor *obj);
void sand_cheep_leap_sink(struct Actor *obj);
void sand_fish_start(struct Actor *obj);
s32 sharkbone_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void sharkbone_bite_hold(struct Actor *obj);
void sand_cheep_leap_swim_off(struct Actor *obj);
void sharkbone_hit_wait(struct Actor *obj);
void sharkbone_bite_end(struct Actor *obj);
void sharkbone_bite_close(struct Actor *obj);

#endif /* GUARD_ACTOR_CHAIN_H */
