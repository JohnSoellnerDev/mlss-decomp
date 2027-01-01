#ifndef GUARD_FIELD_ENEMIES_ENEMY_BASE_H
#define GUARD_FIELD_ENEMIES_ENEMY_BASE_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"

struct Box6;
struct Vec3;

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

/* Loading the boxes of an enemy */
void enemy_load_wander_raw(Enemy *enemy);
void enemy_load_box(s16 *box, FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_mirrored(s16 *box, FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_oriented(s16 *box, FieldObj *enemy, u16 flags, u16 index);
s8 enemy_bros_in_home(Room *room, FieldObj *enemy, s32 margin);
s8 enemy_bros_in_reach(Room *room, FieldObj *enemy, u32 margin);
bool enemy_box_hits_bros(Room *room, FieldObj *enemy, u16 boxFlags, u16 boxIndex, u16 kind);
u8 enemy_body_blocked(Room *room, FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *hitFlags);

/* Moving an enemy to a place */
bool objs_overlap(FieldObj *a, FieldObj *b);
void enemy_start_move(FieldObj *enemy, s32 x, s32 y, s32 speed, bool relative);
void enemy_start_move_z(FieldObj *enemy, s32 z, s32 speed, bool relative);
void enemy_start_move_xyz(FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, bool relative);

/* Wandering about */
s8 enemy_wander_straight(FieldObj *enemy, u16 dist, s32 speed);
s8 enemy_wander_diagonal(FieldObj *enemy, u16 dist, s32 speed);
s8 enemy_wander_to(Room *room, FieldObj *enemy, FieldObj *other, u16 dist, u16 speed, s8 chanceX, s8 chanceY,
                   u16 boxFlags, u16 boxIndex);
s8 enemy_wander_to_diagonal(Room *room, FieldObj *enemy, FieldObj *other, u16 dist, u16 speed, s8 chanceX,
                            s8 chanceY, u16 boxFlags, u16 boxIndex);
bool enemy_leap_z_step(FieldObj *enemy);

/* Distances and boxes */
bool box_around_contains(Box6 *box, FieldObj *center, FieldObj *point);
s32 enemy_distance_xyz(FieldObj *from, FieldObj *to);
s32 enemy_distance_xy(FieldObj *from, FieldObj *to);

/* What an enemy does in its turn */
void enemy_wait_then_run(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_wait(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_rush(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_wander_rush(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_watch_reach(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_watch_home_diagonal(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_watch_home(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_stroll_diagonal(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_stroll(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_run(Room *room, Enemy *enemy);

/* Jumping and falling */
void enemy_start_leap_z(FieldObj *enemy, s32 target, u16 speed, u8 relative, s32 endOffset);
u32 enemy_fall_step_z(FieldObj *enemy);
void enemy_set_fall(FieldObj *enemy, s32 speed, s32 gravity);

/* Moving step by step */
u32 enemy_move_step_1(FieldObj *enemy);
u8 enemy_move_step_2(FieldObj *enemy);
u8 enemy_move_step_3(FieldObj *enemy);
u8 enemy_move_step_4(FieldObj *enemy);
bool enemy_move_step_xyz(FieldObj *enemy);
bool enemy_move_step_z_1(FieldObj *enemy);
bool enemy_move_step_5(FieldObj *enemy);
bool enemy_move_step_z_2(FieldObj *enemy);

/* Moves that take a set time */
void enemy_start_timed_move_z(FieldObj *enemy, s32 target, u16 frames, u8 relative);
bool enemy_move_step_6(FieldObj *enemy);
void enemy_start_timed_move(FieldObj *enemy, s32 x, s32 y, u16 frames, bool relative);

/* Overlaps and blocked cells */
bool objs_overlap_z_1(FieldObj *a, FieldObj *b);
bool objs_overlap_y_1(FieldObj *enemy, FieldObj *other);
bool objs_overlap_x_1(FieldObj *a, FieldObj *b);
bool enemy_cell_blocks(Room *room, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags);

/* Converting vectors to and from fixed point */
void vec3_normalize_fx8(s32 *v, s32 *out);
void vec2_normalize_fx8(s32 *vec, s32 *unit);
void vec3_to_fx8(s32 *src, s32 *dst);
void vec2_to_fx8(s32 *src, s32 *dst);
void vec3_from_fx8(s32 *v, s32 *out);
void vec2_from_fx8(s32 *v, s32 *out);

/* Integer vector maths */
void vec3_normalize_int(s32 *v, s32 *out);
void vec2_normalize_int(s32 *vec, s32 *dir);
s32 vec3_length_int(s32 *v);
s32 vec2_length_int(s32 *vec);
void vec3_cross_int(s32 *vecA, s32 *vecB, s32 *out);
s32 vec3_dot_int(s32 *vecA, s32 *vecB);
s32 vec2_dot_int(s32 *vecA, s32 *vecB);
void vec3_scale_int(s32 *src, s32 scale, s32 *dst);
void vec2_scale_int(s32 *src, s32 scale, s32 *dst);

/* Setting, adding and subtracting vectors */
void vec3_sub_int(Vec3 *a, Vec3 *b, Vec3 *out);
void vec2_sub_int(s32 *a, s32 *b, s32 *out);
void vec3_add_int(s32 *a, s32 *b, s32 *out);
void vec2_add_int(s32 *a, s32 *b, s32 *out);
void vec3_set_int(s32 x, s32 y, s32 z, s32 *out);
void vec2_set_int(s32 x, s32 y, s32 *out);

/* The enemies' modes */
void enemy_mode_50(Room *room, Enemy *enemy);
void enemy_noop_4(void);
void enemy_mode_idle(Room *room, Enemy *enemy);
void enemy_mode_axis_chaser(Room *room, Enemy *enemy);
void enemy_mode_plain_wander(Room *room, Enemy *enemy);

/* The bro the enemies go after: the one find_able_bro picks, else the one the player steers */
inline FieldObj *Room::target_bro()
{
    u8 found;

    if (find_able_bro(&found))
        return *(entries + found);
    return *(entries + playerSteers);
}

#endif /* GUARD_FIELD_ENEMIES_ENEMY_BASE_H */
