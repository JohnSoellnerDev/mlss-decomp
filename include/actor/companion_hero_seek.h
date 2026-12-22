#ifndef GUARD_ACTOR_COMPANION_HERO_SEEK_H
#define GUARD_ACTOR_COMPANION_HERO_SEEK_H

#include "global.h"

struct Actor;
struct Actor;

/* Attacks of Cackletta in her first battle: lightning on one hero after the other or on both, bats that fly in
 * rows, and dark holes that wander about until a hero falls in. */

void cackletta_holes_create(struct Actor *obj);
void cackletta_holes_watch(struct Actor *obj);
void hole_open(struct Actor *obj);
void hole_wander(struct Actor *obj);
void hero_fall_into_hole(struct Actor *obj);
void hero_drop_from_hole(struct Actor *obj);
void hero_land_from_hole(struct Actor *obj);
void hole_close(struct Actor *obj);
void hole_next_spot(struct Actor *obj);
void hole_ready(struct Actor *obj);
void cackletta_holes_laugh(struct Actor *obj);
u32 cackletta_holes(struct Actor *obj);
void hero_out_of_hole(struct Actor *obj);
void cackletta_holes_start(struct Actor *obj);
void cackletta_holes_charge(struct Actor *obj);
void cackletta_holes_throw(struct Actor *obj);
void cackletta_thunder_start(struct Actor *obj);
void cackletta_thunder_lower(struct Actor *obj);
void cackletta_thunder_flash(struct Actor *obj);
void cackletta_thunder_other_hero(struct Actor *obj);
void thunder_second_start(struct Actor *obj);
void cackletta_thunder_end(struct Actor *obj);
void cackletta_thunder_strike(struct Actor *obj);
void cackletta_thunder_point(struct Actor *obj);
u32 cackletta_thunder(struct Actor *obj);
void thunder_second_appear(struct Actor *obj);
void thunder_first_appear(struct Actor *obj);
void thunder_second_strike(struct Actor *obj);
void thunder_first_strike(struct Actor *obj);
void thunder_second_burn(struct Actor *obj);
void thunder_first_burn(struct Actor *obj);
void thunder_second_vanish(struct Actor *obj);
void thunder_first_vanish(struct Actor *obj);
void cackletta_thunder_both_lower(struct Actor *obj);
void cackletta_thunder_both_strike(struct Actor *obj);
void thunder_both_strike(struct Actor *obj);
void thunder_both_burn(struct Actor *obj);
void thunder_both_start(struct Actor *obj);
void cackletta_thunder_both_end(struct Actor *obj);
u32 cackletta_thunder_both(struct Actor *obj);
void thunder_both_vanish(struct Actor *obj);
void thunder_both_appear(struct Actor *obj);
void cackletta_thunder_both_start(struct Actor *obj);
void cackletta_thunder_both_point(struct Actor *obj);
void cackletta_bats_prepare(struct Actor *obj);
void cackletta_bats_send(struct Actor *obj);
void bat_mario_start(struct Actor *obj);
void bat_mario_dive(struct Actor *obj);
void bat_luigi_start(struct Actor *obj);
void bat_luigi_dive(struct Actor *obj);
void bat_middle_start(struct Actor *obj);
void bat_middle_hover(struct Actor *obj);
void bat_luigi_leave(struct Actor *obj);
void bat_luigi_hover(struct Actor *obj);
void bat_mario_leave(struct Actor *obj);
void bat_mario_hover(struct Actor *obj);
void cackletta_bats_end(struct Actor *obj);
u32 cackletta_bats(struct Actor *obj);
void bat_middle_near(struct Actor *obj);
void bat_luigi_near(struct Actor *obj);
void bat_mario_near(struct Actor *obj);
void cackletta_bats_start(struct Actor *obj);
void bat_middle_dive(struct Actor *obj);
void cackletta_bats_dissolve(struct Actor *obj);
void bat_middle_leave(struct Actor *obj);

#endif /* GUARD_ACTOR_COMPANION_HERO_SEEK_H */
