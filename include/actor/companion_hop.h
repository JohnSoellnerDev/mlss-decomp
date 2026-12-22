#ifndef GUARD_ACTOR_COMPANION_HOP_H
#define GUARD_ACTOR_COMPANION_HOP_H

#include "global.h"

struct Actor;
struct Actor;

/* Companion item hop: a thrown body's hop toward its target pose, its pose choice and its removal once off
 * screen. */

void spawn_child_pose(struct Actor *body);
void child_jump_to_pose(struct Actor *body);
void apply_velocity_step(struct Actor *body);
s32 try_lookup_slot(struct Actor *body, struct Actor *partner, s32 kind);
s32 finish_and_remove(struct Actor *body, struct Actor *partner, s32 kind);
void update_pose_if_shown_b(struct Actor *body);
u32 set_pose_mode_6_or_7(struct Actor *body);
u32 set_pose_mode_0_or_1(struct Actor *body);
void move_and_remove_offscreen(struct Actor *body);
void anim2_then_play_flag1(struct Actor *body);
void play_anim_by_flag1(struct Actor *body);
void play_anim_by_flag2(struct Actor *body);

#endif /* GUARD_ACTOR_COMPANION_HOP_H */
