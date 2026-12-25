#ifndef GUARD_BATTLE_ENEMIES_SPINY_H
#define GUARD_BATTLE_ENEMIES_SPINY_H

#include "global.h"

struct Actor;

void spiny_roll_run(struct Actor *obj);
void spiny_roll_running(struct Actor *obj);
void spiny_charge_run(struct Actor *obj);
void spiny_charge_back_off(struct Actor *obj);
void spiny_charge_end(struct Actor *obj);
s32 spiny_charge_touch(struct Actor *obj, struct Actor *partner, s32 face);
void spiny_roll_go_home(struct Actor *obj);

void spiny_roll_bounce_back(struct Actor *obj);
u32 spiny_charge(struct Actor *obj);
u32 spiny_roll(struct Actor *obj);
u32 spiny_random(struct Actor *obj);

void spiny_charge_start(struct Actor *obj);
void spiny_roll_end(struct Actor *obj);
void spiny_roll_start(struct Actor *obj);
void spiny_charge_approach(struct Actor *obj);
void spiny_roll_approach(struct Actor *obj);
void spiny_charge_aim(struct Actor *obj);

void spiny_roll_stop(struct Actor *obj);
void spiny_charge_get_set(struct Actor *obj);
void spiny_roll_curl_up(struct Actor *obj);
void unused_shot_fly(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SPINY_H */
