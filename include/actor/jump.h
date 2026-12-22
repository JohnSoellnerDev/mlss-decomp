#ifndef GUARD_ACTOR_JUMP_H
#define GUARD_ACTOR_JUMP_H

#include "global.h"

struct Actor;

/* Attacks of the Tanoomba (runs up and strikes, or jumps at the hero disguised as a bro), the Troopeas and the
 * Dry Bones (run into the hero) and the Paratroopeas (dive at it). */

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
s32 tanoomba_tail_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
void tanoomba_mimic_end(struct Actor *obj);
s32 tanoomba_strike_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind);
s32 tanoomba_strike_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void tanoomba_strike_end(struct Actor *obj);
void tanoomba_strike_arrive(struct Actor *obj);
void tanoomba_strike_choose_wait(struct Actor *obj);
u32 tanoomba_mimic(struct Actor *obj);
u32 tanoomba_strike(struct Actor *obj);
void tanoomba_strike_hit(struct Actor *obj);
void tanoomba_strike_run(struct Actor *obj);
void tanoomba_strike_hop_up(struct Actor *obj);
void troopea_charge_approach(struct Actor *obj);
void troopea_charge_run(struct Actor *obj);
void paratroopea_dive_down(struct Actor *obj);
void paratroopea_dive_fly(struct Actor *obj);
s32 paratroopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 paratroopea_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void paratroopea_dive_fall(struct Actor *obj);
void paratroopea_dive_end(struct Actor *obj);
u32 paratroopea_dive(struct Actor *obj);
s32 troopea_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind);
s32 troopea_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void troopea_charge_missed(struct Actor *obj);
void troopea_charge_arrive(struct Actor *obj);
u32 attack_skip(void);
u32 troopea_charge(struct Actor *obj);
void paratroopea_dive_start(struct Actor *obj);
void troopea_charge_end(struct Actor *obj);
void troopea_charge_start(struct Actor *obj);
void paratroopea_dive_rise(struct Actor *obj);
void paratroopea_dive_hover(struct Actor *obj);

#endif /* GUARD_ACTOR_JUMP_H */
