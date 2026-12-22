#ifndef GUARD_HERO_PAIR_SETUP_H
#define GUARD_HERO_PAIR_SETUP_H

#include "global.h"

struct Actor;
struct Actor;

/* Hero pair setup: pair motion tuning, random walk before a detach, coin particles and follow children. */

u32 pair_begin_setup(struct Actor *self);
void state_pair_setup_motion(struct Actor *self);
void pair_end_heroes(struct Actor *self);
void spawn_child_on_visible(struct Actor *self);
void hero_random_walk(struct Actor *hero);
void pair_finish_handle(struct Actor *self);
void pair_repeat_countdown(struct Actor *self);
void start_random_handle(struct Actor *self);
void sprite_nodes_fall(struct Actor *self);
void spawn_fall_particle(struct Actor *self);
void pair_switch_wait(struct Actor *self);
void hero_random_walk_reset(struct Actor *self);
void hero_detach_wait(struct Actor *self);
void hero_motion_done(struct Actor *self);
void child_release_when_empty(struct Actor *self);
u32 pair_begin_setup_b(struct Actor *self);
void pair_sum_offsets(struct Actor *self);
void follow_focus_settle(struct Actor *self);
void follow_spawn_child(struct Actor *self);
void follow_focus_x(struct Actor *self);
void prepare_follow_focus(struct Actor *self);
void follow_focus_wait(struct Actor *self);
void set_follow_handle(struct Actor *self);
void follow_focus_end(struct Actor *self);
void reset_follow_state(struct Actor *self);
void release_other_hero(struct Actor *self);
void end_hero_follow(struct Actor *self);
void drop_child_when_empty(struct Actor *self);

#endif /* GUARD_HERO_PAIR_SETUP_H */
