#ifndef GUARD_BATTLE_ENEMIES_ANUBOO_H
#define GUARD_BATTLE_ENEMIES_ANUBOO_H

#include "global.h"

struct Actor;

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

#endif /* GUARD_BATTLE_ENEMIES_ANUBOO_H */
