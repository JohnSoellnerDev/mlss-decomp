#ifndef GUARD_BATTLE_ENEMIES_OHO_JEE_H
#define GUARD_BATTLE_ENEMIES_OHO_JEE_H

#include "global.h"

struct Actor;

void oho_jee_circle_hop_down(struct Actor *obj);
void oho_jee_circle_set_off(struct Actor *obj);
void oho_jee_circle_run(struct Actor *obj);
void oho_jee_round_hop_down(struct Actor *obj);
void oho_jee_round_begin(struct Actor *obj);
void oho_jee_round_side_1(struct Actor *obj);
void oho_jee_round_side_2(struct Actor *obj);
void oho_jee_round_side_3(struct Actor *obj);
void oho_jee_round_side_4(struct Actor *obj);
void oho_jee_round_arrive(struct Actor *obj);
s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *partner, s32 face);
void oho_jee_round_end(struct Actor *obj);
void oho_jee_circle_end(struct Actor *obj);
void oho_jee_circle_arrive(struct Actor *obj);
u32 oho_jee_round(struct Actor *obj);
u32 oho_jee_circle(struct Actor *obj);
void oho_jee_round_set_off(struct Actor *obj);
void oho_jee_round_hop_up(struct Actor *obj);
void oho_jee_circle_hop_up(struct Actor *obj);
s32 oho_jee_round_touch(struct Actor *obj, struct Actor *part, s32 face);

#endif /* GUARD_BATTLE_ENEMIES_OHO_JEE_H */
