#ifndef GUARD_FIELD_ENEMIES_ENEMY_BASE_H
#define GUARD_FIELD_ENEMIES_ENEMY_BASE_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/stack_arg.h"

struct Box6;
struct Room;
struct Vec3;

#define SET_BOX(obj, width, height, depth) \
    {                                      \
        (obj)->boxWidth = (width);         \
        (obj)->boxHeight = (height);       \
        (obj)->boxDepth = (depth);         \
    }

/* Which of the bros enemy_box_hits_bros tests for */
enum BoxHitKind
{
    BOX_HIT_NONE = 0, /* never hits */
    BOX_HIT_FRONT = 1,
    BOX_HIT_BACK = 2,
    BOX_HIT_EITHER = 3,
    BOX_HIT_BOTH = 4
};

/* Which of them enemy_bros_in_home and enemy_bros_in_reach have found */
enum ZoneHit
{
    ZONE_HIT_NONE = -1,
    ZONE_HIT_MARIO = 0,
    ZONE_HIT_LUIGI = 1,
    ZONE_HIT_BOTH = 2
};

void enemy_load_wander_raw(struct FieldObj *enemy);
void enemy_load_box(s16 *box, struct FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_mirrored(s16 *box, struct FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_oriented(s16 *box, struct FieldObj *enemy, u16 flags, u16 index);
s8 enemy_bros_in_home(struct Room *room, struct FieldObj *enemy, s32 margin);
s8 enemy_bros_in_reach(struct Room *room, struct FieldObj *enemy, u32 margin);
bool enemy_box_hits_bros(struct Room *room, struct FieldObj *enemy, u16 boxFlags, u16 boxIndex, u16 kind);
u8 enemy_body_blocked(struct Room *room, struct FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *hitFlags);
bool objs_overlap(struct FieldObj *a, struct FieldObj *b);
void enemy_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 speed, BoolSlotArg relative);
void enemy_start_move_z(struct FieldObj *enemy, s32 z, s32 speed, BoolArg relative);
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, BoolArg relative);

/* The same for a call that puts the constant `relative` into its stack slot (see struct/stack_arg.h) */
#define ENEMY_START_MOVE_XYZ_CONST \
    ((void (*)(struct FieldObj *, s32, s32, s32, s32, BoolSlotArg))enemy_start_move_xyz)

s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed);
s8 enemy_wander_diagonal(struct FieldObj *enemy, u16 dist, s32 speed);
/* Old-style definition: callers pass the arguments as full words. */
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist, u16 speed,
                   s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex);
s8 enemy_wander_to_diagonal(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist,
                            u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex);
bool enemy_leap_z_step(struct FieldObj *enemy);
u8 enemy_dirs_to(struct FieldObj *enemy, struct FieldObj *other, u16 margin, s8 chanceX, s8 chanceY,
                 u16 boxFlags, u16 boxIndex);
void enemy_start_random_wander(struct FieldObj *enemy, s8 (*start_move)(struct FieldObj *, u16, s32));
bool box_around_contains(struct Box6 *box, struct FieldObj *center, struct FieldObj *point);
u32 enemy_distance_xyz(struct FieldObj *from, struct FieldObj *to);
u32 enemy_distance_xy(struct FieldObj *from, struct FieldObj *to);
void enemy_wait_then_run(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_wander_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_watch_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_watch_home_diagonal(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_watch_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_stroll_diagonal(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_run(struct Room *room, struct FieldObj *enemy);
void enemy_start_leap_z(struct FieldObj *enemy, s32 target, u16 speed, u8 relative, s32 endOffset);
u32 enemy_fall_step_z(struct FieldObj *enemy);
void enemy_set_fall(struct FieldObj *enemy, s32 speed, s32 gravity);
u32 enemy_move_step_1(struct FieldObj *enemy);
u8 enemy_move_step_2(struct FieldObj *enemy);
u8 enemy_move_step_3(struct FieldObj *enemy);
u8 enemy_move_step_4(struct FieldObj *enemy);
bool enemy_move_step_xyz(struct FieldObj *enemy);
bool enemy_move_step_z_1(struct FieldObj *enemy);
bool enemy_move_step_5(struct FieldObj *enemy);
bool enemy_move_step_z_2(struct FieldObj *enemy);
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 target, u16 frames, u8 relative);
bool enemy_move_step_6(struct FieldObj *enemy);
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, BoolArg relative);
bool objs_overlap_z_1(struct FieldObj *a, struct FieldObj *b);
bool objs_overlap_y_1(struct FieldObj *enemy, struct FieldObj *other);
bool objs_overlap_x_1(struct FieldObj *a, struct FieldObj *b);
bool enemy_cell_blocks(struct Room *room, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags);
void enemy_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_wander_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_watch_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_watch_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void vec3_normalize_fx8(s32 *v, s32 *out);
void vec2_normalize_fx8(s32 *vec, s32 *unit);
void vec3_to_fx8(s32 *src, s32 *dst);
void vec2_to_fx8(s32 *src, s32 *dst);
void vec3_from_fx8(s32 *v, s32 *out);
void vec2_from_fx8(s32 *v, s32 *out);
void vec3_normalize_int(s32 *v, s32 *out);
void vec2_normalize_int(s32 *vec, s32 *dir);
s32 vec3_length_int(s32 *v);
s32 vec2_length_int(s32 *vec);
void vec3_cross_int(s32 *vecA, s32 *vecB, s32 *out);
s32 vec3_dot_int(s32 *vecA, s32 *vecB);
s32 vec2_dot_int(s32 *vecA, s32 *vecB);
void vec3_scale_int(s32 *src, s32 scale, s32 *dst);
void vec2_scale_int(s32 *src, s32 scale, s32 *dst);
void vec3_sub_int(struct Vec3 *a, struct Vec3 *b, struct Vec3 *out);
void vec2_sub_int(s32 *a, s32 *b, s32 *out);
void vec3_add_int(s32 *a, s32 *b, s32 *out);
void vec2_add_int(s32 *a, s32 *b, s32 *out);
void vec3_set_int(s32 x, s32 y, s32 z, s32 *out);
void vec2_set_int(s32 x, s32 y, s32 *out);
void axis_chaser_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void axis_chaser_start_step(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void axis_chaser_pick_step(struct FieldObj *enemy, struct FieldObj *target, u8 snap, s32 *step);
void enemy_mode_50(struct Room *room, struct FieldObj *enemy);
void enemy_noop_4(void);
void enemy_mode_idle(struct Room *room, struct FieldObj *enemy);
void enemy_mode_axis_chaser(struct Room *room, struct FieldObj *enemy);
void enemy_mode_plain_wander(struct Room *room, struct FieldObj *enemy);
void enemy_idle(struct Room *room, struct FieldObj *enemy);
void enemy_run_1(struct Room *room, struct FieldObj *enemy);
void enemy_run_2(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_ENEMIES_ENEMY_BASE_H */
