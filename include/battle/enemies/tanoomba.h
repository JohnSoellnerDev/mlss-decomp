#ifndef GUARD_BATTLE_ENEMIES_TANOOMBA_H
#define GUARD_BATTLE_ENEMIES_TANOOMBA_H

#include "global.h"

struct Actor;

void tanoomba_strike_hop_down(struct Actor *obj);
void tanoomba_strike_step_back(struct Actor *obj);

void tanoomba_mimic_start(struct Actor *obj);
void tanoomba_mimic_ready(struct Actor *obj);
void tanoomba_mimic_next_hop(struct Actor *obj);
void tanoomba_mimic_hop_closer(struct Actor *obj);
void tanoomba_mimic_hop_in_front(struct Actor *obj);
void tanoomba_mimic_hop_fly(struct Actor *obj);
void tanoomba_mimic_stomp(struct Actor *obj);

void tanoomba_mimic_jump_home(struct Actor *obj);
void tanoomba_mimic_fly_home(struct Actor *obj);
void tanoomba_mimic_fall(struct Actor *obj);
void tanoomba_mimic_unmasked(struct Actor *obj);
s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void tanoomba_mimic_end(struct Actor *obj);

s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 face);
s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 face);
void tanoomba_strike_end(struct Actor *obj);
void tanoomba_strike_arrive(struct Actor *obj);
void tanoomba_strike_choose_wait(struct Actor *obj);
u32 tanoomba_mimic(struct Actor *obj);
u32 tanoomba_strike(struct Actor *obj);
void tanoomba_strike_hit(struct Actor *obj);
void tanoomba_strike_run(struct Actor *obj);
void tanoomba_strike_hop_up(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_TANOOMBA_H */
