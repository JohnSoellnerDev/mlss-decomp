#ifndef GUARD_BATTLE_ENEMIES_LASER_SNIFIT_H
#define GUARD_BATTLE_ENEMIES_LASER_SNIFIT_H

#include "global.h"

struct Actor;

void laser_snifit_beam_shoot(struct Actor *obj);
void laser_beam_grow(struct Actor *obj);
void laser_beam_fly(struct Actor *obj);
void laser_snifit_beam_end(struct Actor *obj);
u32 laser_snifit_beam(struct Actor *obj);
void laser_snifit_beam_approach(struct Actor *obj);
void laser_snifit_beam_arrive(struct Actor *obj);
void laser_snifit_beam_ready(struct Actor *obj);
void laser_snifit_beam_charge(struct Actor *obj);
void laser_snifit_beam_charge_wait(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_LASER_SNIFIT_H */
