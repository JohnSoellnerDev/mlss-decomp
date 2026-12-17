#ifndef GUARD_HERO_PAIR_SETUP_H
#define GUARD_HERO_PAIR_SETUP_H

#include "global.h"

struct Actor;
struct HeroBody;

/* Hero pair setup: pair motion tuning, random walk before a detach, coin particles and follow children. */

u32 pair_begin_setup(struct Actor *obj);
void state_pair_setup_motion(struct Actor *obj);
void pair_end_heroes(struct Actor *obj);
void spawn_child_on_visible(struct Actor *obj);
void hero_random_walk(struct Actor *hero);
void pair_finish_handle(struct Actor *obj);
void pair_repeat_countdown(struct Actor *obj);
void start_random_handle(struct Actor *obj);
void sprite_nodes_fall(struct Actor *actor);
void spawn_fall_particle(struct Actor *obj);
void pair_switch_wait(struct Actor *obj);
void hero_random_walk_reset(struct Actor *obj);
void hero_detach_wait(struct Actor *obj);
void hero_motion_done(struct Actor *body);
void child_release_when_empty(struct Actor *obj);
u32 pair_begin_setup_b(struct Actor *obj);
void pair_sum_offsets(struct Actor *obj);
void follow_focus_settle(struct Actor *obj);
void follow_spawn_child(struct HeroBody *body);
void follow_focus_x(struct HeroBody *body);
void prepare_follow_focus(struct HeroBody *body);
void follow_focus_wait(struct HeroBody *body);
void set_follow_handle(struct HeroBody *body);
void follow_focus_end(struct HeroBody *body);
void reset_follow_state(struct HeroBody *body);
void release_other_hero(struct HeroBody *body);
void end_hero_follow(struct HeroBody *body);
void drop_child_when_empty(struct HeroBody *body);

#endif /* GUARD_HERO_PAIR_SETUP_H */
