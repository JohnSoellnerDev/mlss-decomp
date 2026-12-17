#ifndef GUARD_ACTOR_COMPANION_HOP_H
#define GUARD_ACTOR_COMPANION_HOP_H

#include "global.h"

struct HeroBody;
struct Actor;

/* Companion item hop: a thrown body's hop toward its target pose, its pose choice and its removal once off screen. */

void spawn_child_pose(struct HeroBody *body);
void child_jump_to_pose(struct HeroBody *body);
void apply_velocity_step(struct HeroBody *body);
u32 try_lookup_slot(struct HeroBody *body, struct Actor *arg);
u32 finish_and_remove(struct HeroBody *body);
void update_pose_if_shown_b(struct HeroBody *body);
u32 set_pose_mode_6_or_7(struct HeroBody *body);
u32 set_pose_mode_0_or_1(struct HeroBody *body);
void move_and_remove_offscreen(struct HeroBody *body);
void anim2_then_play_flag1(struct HeroBody *body);
void play_anim_by_flag1(struct HeroBody *body);
void play_anim_by_flag2(struct HeroBody *body);

#endif /* GUARD_ACTOR_COMPANION_HOP_H */
