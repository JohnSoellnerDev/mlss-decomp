#ifndef GUARD_BATTLE_ACTOR_H
#define GUARD_BATTLE_ACTOR_H

#include "global.h"

struct Actor;
struct ActorPart;
struct Sprite;
struct TaskNode;

/* the follower actor_spawn_hitbox last spawned (the attack hitbox) */
extern struct Actor *gEffectFollower;

void actor_spring_home(struct Actor *obj);

void enemy_start_attack(struct Actor *obj, struct Actor *target, u32 index);
void enemy_start_attack_alone(struct Actor *obj, struct Actor *target, s32 index);
void actor_walk_home(struct Actor *obj);
void actor_walk_home_step(struct Actor *obj);
bool enemy_defeat(struct Actor *obj);

void hero_start_return(struct Actor *obj);
struct Actor *actor_spawn_hitbox(struct Actor *obj, u32 row);
void hitbox_follow(struct Actor *obj);
void hero_hop_home(struct Actor *obj);
void hero_hop_home_step(struct Actor *obj);
void hero_drop_back_walk(struct Actor *obj);
s32 enemy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 hammer_contact_check(struct Actor *obj, struct Actor *partner, s32 face);

struct Sprite *enemy_front_sprite(struct Actor *obj);
void heroes_in_front_step(struct TaskNode *task);
void heroes_in_front_end(struct TaskNode *task);
void heroes_draw_in_front(struct Actor *obj);
s32 attack_routine_none(struct Actor *obj);
s32 enemy_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
u32 jump_contact_check(struct Actor *obj, struct Actor *other, u32 face);
void hero_drop_back(struct Actor *obj);
void hero_hop_home_wait(struct Actor *obj);
void hero_jump_in_place(struct Actor *obj, u32 peak, u32 speed);
void bros_start_fleeing(void);

void part_remove(struct ActorPart *obj);
void actor_play_timed(struct Actor *obj, s32 action, s32 duration);
void enemy_defeat_land(struct TaskNode *task);
void enemy_defeated_wait(struct Actor *obj);
bool enemy_defeat_all_parts(struct Actor *obj);

void enemy_go_home(struct Actor *obj);
void enemy_go_home_when_there(struct Actor *obj);
void enemy_go_home_when_standing(struct Actor *obj);
void actor_end_attack(struct Actor *obj);
void enemy_wait_attack(struct Actor *obj);
void actor_spring_home_delayed(struct Actor *obj);

u32 actors_touch(struct Actor *obj, struct Actor *other);
struct ActorPart *other_hero(struct ActorPart *obj);
struct ActorPart *other_active_hero(struct ActorPart *rec);
s32 actor_top_z(struct Actor *obj);

void actor_carry_other_hero(struct Actor *obj);
void actor_set_progress(struct Actor *obj, s32 progress);
u32 actor_tick_progress(struct Actor *obj);
bool actor_progress_done(struct Actor *obj);
void actor_set_glide_speed(struct Actor *obj, s32 speed);
void actor_set_glide_frames(struct Actor *obj, s32 frames);
bool actor_fall_step(struct Actor *obj);

s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight);
u32 arc_through_peak(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v);
s32 fall_frames(s32 speed, s32 accel, s32 distance);
s32 actor_fall_frames(struct Actor *obj);
s32 set_velocity_3d(u16 *outX, u16 *outY, u16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
s32 set_velocity_2d(u16 *outX, u16 *outY, s32 dx, s32 dy, s32 speed);

void heroes_in_front_start(struct TaskNode *task);
void hero_drop_back_land(struct Actor *obj);
void hero_defeated_wait(struct Actor *obj);
void actor_play_timed_wait(struct Actor *obj);
void enemy_defeat_effect(struct TaskNode *task);
void enemy_defeat_when_down(struct TaskNode *task);
void enemy_go_home_wait(struct Actor *obj);
void hero_jump_wait_landing(struct Actor *obj);

bool path_step(struct Actor *obj);
bool path_jump_step(struct Actor *obj);
bool path_accel_step(struct Actor *obj);
bool path_coarse_step(struct Actor *obj);
void path_set_speed(struct Actor *obj, u32 speed);
void path_set_jump_speed(struct Actor *obj, u32 speed);
void path_set_accel(struct Actor *obj, u32 startSpeed, u32 accel);
void path_set_frames(struct Actor *obj, s32 frames);
bool path_advance(struct Actor *obj);
void path_set_jump(struct Actor *obj, s32 speed, s32 peak);
void path_set_end(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
bool path_advance_flagged(struct Actor *obj);

void hero_jump_landed(struct Actor *obj);
void hero_jump(struct Actor *obj);
void hero_crouch_and_jump(struct Actor *obj);

void actor_finish_path(struct Actor *obj);
void hero_finish_walk(struct Actor *obj);
void hero_crouch_release(struct Actor *obj);
void actor_finish_path_wait(struct Actor *obj);
void hero_finish_walk_wait(struct Actor *obj);

#endif /* GUARD_BATTLE_ACTOR_H */
