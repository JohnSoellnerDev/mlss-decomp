#ifndef GUARD_HERO_PAIR_SETUP_H
#define GUARD_HERO_PAIR_SETUP_H

#include "global.h"

struct Actor;

/* The bros run from the battle, each with the own button (mash A for Mario, B for Luigi), and lose coins on the
 * way. The file has two ways of it: flee_* when both run, where the level, speed and stache of the enemies decide
 * how fast it goes (struct FleeTuning), and flee_carrying_* with fixed values when one bro carries the other. */

u32 flee_start(struct Actor *self);
void flee_init(struct Actor *self);
void flee_hop_back(struct Actor *self);
void flee_first_run(struct Actor *self);
void flee_run(struct Actor *hero);
void flee_stumble(struct Actor *self);
void flee_stumble_wait(struct Actor *self);
void flee_other_wait_start(struct Actor *self);
void flee_coins_fall(struct Actor *self);
void flee_drop_coin(struct Actor *self);
void flee_other_wait(struct Actor *self);
void flee_run_again(struct Actor *self);
void flee_leave(struct Actor *self);
void flee_hop_land(struct Actor *self);
void flee_leave_wait(struct Actor *self);
u32 flee_carrying_start(struct Actor *self);
void flee_carrying_init(struct Actor *self);
void flee_carrying_hop_back(struct Actor *self);
void flee_carrying_first_run(struct Actor *self);
void flee_carrying_run(struct Actor *self);
void flee_carrying_stumble(struct Actor *self);
void flee_carrying_stumble_wait(struct Actor *self);
void flee_carrying_other_wait_start(struct Actor *self);
void flee_carrying_other_wait(struct Actor *self);
void flee_carrying_run_again(struct Actor *self);
void flee_carrying_leave(struct Actor *self);
void flee_carrying_hop_land(struct Actor *self);
void flee_carrying_leave_wait(struct Actor *self);

#endif /* GUARD_HERO_PAIR_SETUP_H */
