#ifndef GUARD_BATTLE_BROS_ITEM_USE_H
#define GUARD_BATTLE_BROS_ITEM_USE_H

#include "global.h"

struct Actor;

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
void revive_give_mushroom(struct Actor *self);
void revive_jump_home(struct Actor *self);
void revive_mushroom_eaten(struct Actor *self);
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

#endif /* GUARD_BATTLE_BROS_ITEM_USE_H */
