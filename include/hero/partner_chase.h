#ifndef GUARD_HERO_PARTNER_CHASE_H
#define GUARD_HERO_PARTNER_CHASE_H

#include "global.h"

struct Actor;

/* Two things that share this file: the shell of a Troopea after a bro has jumped on it (it bounces between the
 * enemies and the two bros until somebody misses it), and the use of an item in battle: drinks and food thrown
 * to one bro or both, and the mushroom that wakes up a bro without HP. */

u32 shell_start_bouncing(struct Actor *self);
void shell_kick_at_enemy(struct Actor *self);
void shell_fly_to_enemy(struct Actor *self);
void shell_fly_to_bro(struct Actor *self);
void shell_wait(struct Actor *self);
s32 shell_contact_jump(struct Actor *body, struct Actor *other, s32 kind);
s32 shell_contact_hurt(struct Actor *body, struct Actor *partner, s32 kind);
void shell_withdraw(struct Actor *self);
void shell_spin(struct Actor *self);
void shell_spin_wait(struct Actor *self);
u32 item_use_start(struct Actor *self);
void item_use_bros_go_home(struct Actor *self);
void item_use_get_ready(struct Actor *self);
void item_use_choose(struct Actor *self);
void item_throw_food(struct Actor *self);
void item_throw_food_fly(struct Actor *self);
void item_food_arrive(struct Actor *self);
void item_take_effect(struct Actor *self);
void revive_jump_to_bro(struct Actor *self);
void revive_land(struct Actor *self);
void revive_give_mushroom(struct Actor *user);
void revive_jump_home(struct Actor *self);
void revive_mushroom_eaten(struct Actor *item);
void revive_stand_up(struct Actor *self);
void item_pour_drink(struct Actor *self);
void item_throw_drink(struct Actor *self);
void item_drink_arrive(struct Actor *self);
void item_open_drink(struct Actor *self);
void revive_bro_jump(struct Actor *self);
void revive_jump_home_wait(struct Actor *self);
void revive_show_mushroom(struct Actor *self);
void item_end(struct Actor *self);
void revive_bro_land(struct Actor *self);
void revive_cheer(struct Actor *self);
void revive_cheer_mario(struct Actor *self);
void revive_cheer_luigi(struct Actor *self);
void revive_cheer_end(struct Actor *self);

#endif /* GUARD_HERO_PARTNER_CHASE_H */
