#ifndef GUARD_BATTLE_ACTOR_H
#define GUARD_BATTLE_ACTOR_H

#include "global.h"

struct Actor;
struct ActorPart;
struct Sprite;
struct TaskNode;

/* the follower actor_spawn_hitbox last spawned (the attack hitbox) */
extern Actor *gEffectFollower;

void enemy_start_attack(Actor *obj, Actor *target, u32 index);
void enemy_start_attack_alone(Actor *obj, Actor *target, s32 index);
void actor_walk_home(Actor *obj);
bool enemy_defeat(Actor *obj);

void hero_start_return(Actor *obj);
Actor *actor_spawn_hitbox(Actor *obj, u32 row);
void hitbox_follow(Actor *obj);
s32 enemy_hit_by_jump(Actor *obj, Actor *partner, s32 face);
s32 hammer_contact_check(Actor *obj, Actor *partner, s32 face);

Sprite *enemy_front_sprite(Actor *obj);
void heroes_draw_in_front(Actor *obj);
bool attack_routine_none(Actor *obj);
s32 enemy_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
u32 jump_contact_check(Actor *obj, Actor *other, u32 face);
void hero_jump_in_place(Actor *obj, u32 peak, u32 speed);
void bros_start_fleeing(void);

void part_remove(ActorPart *obj);
void actor_play_timed(Actor *obj, s32 action, s32 duration);
bool enemy_defeat_all_parts(Actor *obj);

void enemy_go_home(Actor *obj);
void enemy_go_home_when_there(Actor *obj);
void actor_end_attack(Actor *obj);
void actor_spring_home_delayed(Actor *obj);

u32 actors_touch(Actor *obj, Actor *other);
ActorPart *other_hero(ActorPart *obj);
ActorPart *other_active_hero(ActorPart *rec);
s32 actor_top_z(Actor *obj);

void actor_carry_other_hero(Actor *obj);
void actor_set_progress(Actor *obj, s32 progress);
u32 actor_tick_progress(Actor *obj);
bool actor_progress_done(Actor *obj);
void actor_set_glide_speed(Actor *obj, s32 speed);
bool actor_fall_step(Actor *obj);

s32 parabola_height(s32 fraction, s32 span, s32 offset, s32 baseHeight);
u32 arc_through_peak(s32 *outA, s32 *outB, s32 lo, s32 hi, s32 v);
s32 actor_fall_frames(Actor *obj);
s32 set_velocity_3d(s16 *outX, s16 *outY, s16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
s32 set_velocity_2d(s16 *outX, s16 *outY, s32 dx, s32 dy, s32 speed);

bool path_step(Actor *obj);
bool path_jump_step(Actor *obj);
bool path_accel_step(Actor *obj);
bool path_coarse_step(Actor *obj);
void path_set_speed(Actor *obj, u32 speed);
void path_set_jump_speed(Actor *obj, u32 speed);
void path_set_accel(Actor *obj, u32 startSpeed, u32 accel);
void path_set_frames(Actor *obj, s32 frames);
bool path_advance(Actor *obj);
void path_set_jump(Actor *obj, s32 speed, s32 peak);
void path_set_end(Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
bool path_advance_flagged(Actor *obj);

void hero_jump(Actor *obj);

void actor_finish_path(Actor *obj);

#endif /* GUARD_BATTLE_ACTOR_H */
