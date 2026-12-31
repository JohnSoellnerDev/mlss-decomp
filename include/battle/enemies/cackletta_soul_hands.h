#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H

#include "global.h"

struct Actor;

void soul_hands_appear(struct Actor *obj);
void soul_hand_strike(struct Actor *obj);

void soul_ball_charge(struct Actor *obj);
s32 soul_ball_on_hammer(struct Actor *obj, struct Actor *bro, s32 face);
void soul_ball_fly(struct Actor *obj);

s32 soul_hand_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 soul_hand_on_touch(struct Actor *obj, struct Actor *partner, s32 face);
void soul_hand_partner_falls(struct Actor *bro);
void soul_hand_bro_falls(struct Actor *bro);
void soul_hand_go_home(struct Actor *obj);
void soul_hand_strike_over(struct Actor *obj);
void soul_hand_rest(struct Actor *obj);
void soul_hand_fly_to_bro(struct Actor *obj);
void soul_hands_sync(struct Actor *obj);

u32 soul_ball_start(struct Actor *obj);
u32 soul_hands_start_left(struct Actor *obj);
u32 soul_hands_start_right(struct Actor *obj);
u32 soul_hands_start_both(struct Actor *obj);

void soul_ball_launch(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H */
