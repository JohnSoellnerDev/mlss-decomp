#ifndef GUARD_ENEMY_ENEMY_MOTION_H
#define GUARD_ENEMY_ENEMY_MOTION_H

#include "global.h"
#include "struct/vtable.h"
#include "struct/stack_arg.h"

struct FieldObj;
struct EnemySteps;
struct Box6;
struct Room;
struct Vec3;

/* What the enemies on the map have in common: moves, hops, wandering, looking for the bros and the
 * parameters from the ROM; also the states of the simpler enemies. */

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

void enemy_start_boomerang(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_start_accel_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_start_move_forward(struct FieldObj *enemy);
void enemy_try_start_hop(struct FieldObj *enemy);
void enemy_try_start_jump(struct FieldObj *enemy);
void enemy_try_start_swoop(struct FieldObj *enemy);
void enemy_walk_step(struct FieldObj *enemy);
void enemy_straight_move_step(struct FieldObj *enemy);
void enemy_boomerang_step(struct FieldObj *enemy);
void enemy_accel_move_step(struct FieldObj *enemy);
void enemy_hop_step(struct FieldObj *enemy);
void enemy_circle_step(struct FieldObj *enemy);
u32 enemy_pick_dir_to_bro(struct Room *room, struct FieldObj *enemy);
void enemy_load_wander(struct FieldObj *enemy, s16 index);
void enemy_load_packed_wander(struct FieldObj *enemy, s16 index);
void enemy_load_area(struct FieldObj *enemy, s16 index);
void enemy_load_path(struct FieldObj *enemy, s16 index);
void sworm_load_orbit(struct FieldObj *enemy, s16 index);
u8 enemy_check_move(struct Room *room, struct FieldObj *enemy);
u8 enemy_on_buried_luigi(struct Room *room, struct FieldObj *enemy, u32 x, u32 y, u32 z);
u32 hop_height(u32 frames, u32 dist, u32 height, u32 speed);
struct FieldObj *room_entry_or_bro(struct Room *owner, u16 index);
void enemy_load_bob(struct FieldObj *enemy, s16 index);
void enemy_load_timer(struct FieldObj *enemy, s16 index);
void enemy_load_area_bytes(struct FieldObj *enemy, s16 index);
void enemy_load_area_tiles(struct FieldObj *enemy, s16 index);
void enemy_load_waits(struct FieldObj *enemy, s16 index);
void enemy_pick_speed(struct FieldObj *enemy);
void enemy_noop_1(void);
void enemy_noop_2(void);
void dry_bones_wait_then_run(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_bob_step(struct FieldObj *enemy);
void enemy_jump_step(struct FieldObj *enemy);
void enemy_noop_3(void);
void enemy_spawner_open(struct Room *room, struct FieldObj *enemy);
void enemy_next_handler(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void beanie_get_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_run_until_ready(struct Room *room, struct FieldObj *enemy);
void spiny_walker_enter(struct Room *room, struct FieldObj *enemy);
void spiny_wanderer_enter(struct Room *room, struct FieldObj *enemy);
void spiny_walker_start(struct Room *room, struct FieldObj *enemy);
void spiny_wanderer_start(struct Room *room, struct FieldObj *enemy);
void enemy_start_hop_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_move_around(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_circle(struct Room *room, struct FieldObj *enemy);
void enemy_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_turn_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_run_hopping(struct Room *room, struct FieldObj *enemy);
void enemy_end_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_path_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_path_start_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_run_bobbing(struct Room *room, struct FieldObj *enemy);
void enemy_mode_spawner(struct Room *room, struct FieldObj *enemy);
void enemy_mode_hop_around(struct Room *room, struct FieldObj *enemy);
void enemy_mode_wander_around(struct Room *room, struct FieldObj *enemy);
void enemy_mode_circle(struct Room *room, struct FieldObj *enemy);
void enemy_mode_turn_hop(struct Room *room, struct FieldObj *enemy);
void enemy_mode_wander_hop(struct Room *room, struct FieldObj *enemy);
void enemy_mode_path_reversing(struct Room *room, struct FieldObj *enemy);
void enemy_mode_path(struct Room *room, struct FieldObj *enemy);
void enemy_mode_wander(struct Room *room, struct FieldObj *enemy);
void enemy_load_wander_raw(struct FieldObj *enemy);
void enemy_load_box(s16 *box, struct FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_mirrored(s16 *out, struct FieldObj *enemy, u16 flags, u16 index);
void enemy_load_box_oriented(s16 *out, struct FieldObj *enemy, u32 flagsArg, u32 offsetArg);
s8 enemy_bros_in_home(struct Room *room, struct FieldObj *enemy, s32 margin);
s8 enemy_bros_in_reach(struct Room *room, struct FieldObj *enemy, u32 margin);
u8 enemy_box_hits_bros(struct Room *room, struct FieldObj *enemy, u16 boxFmt, u16 boxOffset, u16 kind);
u8 enemy_body_blocked(struct Room *room, struct FieldObj *enemy, s32 x, s32 y, s32 z, u8 dir, u16 *flags);
u32 objs_overlap(struct FieldObj *a, struct FieldObj *b);
void enemy_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 speed, SlotFlagArg relative);
void enemy_start_move_z(struct FieldObj *enemy, s32 z, s32 speed, ByteArg relative);
void enemy_start_move_xyz(struct FieldObj *enemy, s32 x, s32 y, s32 z, s32 speed, ByteArg relative);
/* The same for a call that puts the constant `relative` into its stack slot (see struct/stack_arg.h) */
#define ENEMY_START_MOVE_XYZ_CONST \
    ((void (*)(struct FieldObj *, s32, s32, s32, s32, SlotFlagArg))enemy_start_move_xyz)
s8 enemy_wander_straight(struct FieldObj *enemy, u16 dist, s32 speed);
s8 enemy_wander_diagonal(struct FieldObj *enemy, u16 dist, s32 speed);
/* Old-style definition: callers pass the arguments as full words. */
s8 enemy_wander_to(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, s32 distArg,
                   s32 speedArg, s8 chanceX, s8 chanceY, s32 boxFlagsArg, s32 boxIndexArg);
s8 enemy_wander_to_diagonal(struct Room *room, struct FieldObj *enemy, struct FieldObj *other, u16 dist,
                            u16 speed, s8 chanceX, s8 chanceY, u16 boxFlags, u16 boxIndex);
u8 enemy_leap_z_step(struct FieldObj *enemy);
u8 enemy_dirs_to(struct FieldObj *enemy, struct FieldObj *other, u16 margin, s8 chanceX, s8 chanceY,
                 u16 boxFlags, u16 boxIndex);
void enemy_start_random_wander(struct FieldObj *enemy, s8 (*callback)(struct FieldObj *, u16, s32));
u32 box_around_contains(struct Box6 *box, struct FieldObj *center, struct FieldObj *point);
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
void enemy_start_leap_z(struct FieldObj *enemy, s32 zTo, u16 speed, u8 relative, s32 zLimit);
u32 enemy_fall_step_z(struct FieldObj *enemy);
void enemy_set_fall(struct FieldObj *enemy, s32 zVel, s32 zRest);
u32 enemy_move_step_1(struct FieldObj *enemy);
u8 enemy_move_step_2(struct FieldObj *enemy);
u8 enemy_move_step_3(struct FieldObj *enemy);
u8 enemy_move_step_4(struct FieldObj *enemy);
u8 enemy_move_step_xyz(struct FieldObj *enemy);
u32 enemy_move_step_z_1(struct FieldObj *enemy);
u8 enemy_move_step_5(struct FieldObj *enemy);
u32 enemy_move_step_z_2(struct FieldObj *enemy);
void enemy_start_timed_move_z(struct FieldObj *enemy, s32 target, u16 frames, u8 rel);
u32 enemy_move_step_6(struct FieldObj *enemy);
void enemy_start_timed_move(struct FieldObj *enemy, s32 x, s32 y, u16 frames, ByteArg relative);
s32 objs_overlap_z_1(struct FieldObj *a, struct FieldObj *b);
u8 objs_overlap_y_1(struct FieldObj *enemy, struct FieldObj *other);
u8 objs_overlap_x_1(struct FieldObj *a, struct FieldObj *b);
u32 enemy_cell_blocks(struct Room *obj, s32 x, s32 y, s32 z, s32 span, u8 dir, u16 *hitFlags);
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
void fly_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void super_fly_wander(struct Room *room, struct FieldObj *enemy);
void super_fly_chase(struct Room *room, struct FieldObj *enemy);
void super_fly_enter_chase(struct Room *room, struct FieldObj *enemy);
void super_fly_enter_wander(struct Room *room, struct FieldObj *enemy);
void super_fly_start(struct Room *room, struct FieldObj *enemy);
void fly_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void fighter_fly_start(struct Room *room, struct FieldObj *enemy);
void super_fly_start_chase_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void fighter_fly_enter_wander(struct Room *room, struct FieldObj *enemy);
void beanie_wander(struct Room *room, struct FieldObj *enemy);
void beanie_chase(struct Room *room, struct FieldObj *enemy);
void beanie_zone_wander(struct Room *room, struct FieldObj *enemy);
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy);
void dry_bones_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_ready_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_throw(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_throw(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_enter_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_start(struct Room *room, struct FieldObj *enemy);
void dry_bones_catch_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_enter_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_start(struct Room *room, struct FieldObj *enemy);
void beanie_zone_enter_wander(struct Room *room, struct FieldObj *enemy);
void beanie_zone_start(struct Room *room, struct FieldObj *enemy);
void beanie_dash(struct Room *room, struct FieldObj *enemy);
void beanie_enter_chase(struct Room *room, struct FieldObj *enemy);
void beanie_enter_wander(struct Room *room, struct FieldObj *enemy);
void beanie_start(struct Room *room, struct FieldObj *enemy);
void beanie_rest(struct Room *room, struct FieldObj *enemy);
void hoverer_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_wait_hidden(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_try_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_stand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_start(struct Room *room, struct FieldObj *enemy);
void hoverer_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hoverer_start(struct Room *room, struct FieldObj *enemy);
void sworm_enter_hidden(struct Room *room, struct FieldObj *enemy);
void hoverer_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hoverer_enter_wander(struct Room *room, struct FieldObj *enemy);
void troopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_ready_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void troopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start(struct Room *room, struct FieldObj *enemy);
void paratroopea_run(struct Room *room, struct FieldObj *enemy);
void paratroopea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
u8 enemy_bro_in_sight(struct Room *room, struct FieldObj *enemy);
u8 paratroopea_can_land(struct Room *room, struct FieldObj *enemy, s32 h0, s32 h1, s32 h2);
void paratroopea_take_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_held_start(struct Room *room, struct FieldObj *enemy);
void sharpea_fly(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void lakipea_start(struct Room *room, struct FieldObj *enemy);
void lakipea_run(struct Room *room, struct FieldObj *enemy);
void lakipea_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void lakipea_throw_sharpea(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void lakipea_move_thrown(struct Room *room, struct FieldObj *enemy);
void lakipea_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void dry_bones_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_throw_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_fly_bone(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_strike(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_climb(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void paratroopea_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sharpea_start_rush(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

/* Starts to wait `frames` frames (enemy_wait); then the step `then` follows. */
#define ENEMY_WAIT(ai, steps, frames, then) \
    {                                       \
        (ai)->waitTimer = (frames);         \
        (steps)->now = enemy_wait;          \
        (steps)->afterWait = (then);        \
    }

/* Shows an animation from the frame `frame` on (-1: from its first one). */
#define ENEMY_SHOW_ANIM(enemy, anim, frame)                         \
    {                                                               \
        sprite_set_anim((enemy)->sprite, (anim), (frame), NULL, 0); \
        sprite_step_anim((enemy)->sprite);                          \
    }

/* The box for the bros and the one for the map get the same size (24.8). */
#define SET_BODY_BOX(body, width, height, depth) \
    {                                            \
        (body)->tileBoxWidth = (width);          \
        (body)->boxWidth = (width);              \
        (body)->tileBoxHeight = (height);        \
        (body)->boxHeight = (height);            \
        (body)->tileBoxDepth = (depth);          \
        (body)->boxDepth = (depth);              \
    }

/* Goes down by moveStepZ; the animation is held once it has run. */
#define ENEMY_SINK(enemy)                         \
    {                                             \
        if ((enemy)->sprite->flags.bits.animDone) \
            (enemy)->state = OBJ_STATE_STILL;     \
        (enemy)->zOffset -= (enemy)->moveStepZ;   \
    }

/* The place the enemy returns to is where it is now. `ai` is its FieldObj.ai. */
#define ENEMY_SET_HOME(enemy, ai)             \
    {                                         \
        (ai)->homeX = (enemy)->posX;          \
        (ai)->homeY = (enemy)->posY;          \
        (ai)->homeZ = (enemy)->posZ;          \
        (ai)->homeZOffset = (enemy)->zOffset; \
    }

/* How far apart two places are along one axis */
static inline s32 axis_length(s32 delta)
{
    if (delta < 0)
        delta = -delta;
    return delta;
}

/* The bro an enemy goes for: the active one, or the leader if none is active. */
#define FIND_ABLE_BRO(room, bro, broIndex)        \
    {                                             \
        if (!room_find_able_bro(room, &broIndex)) \
            broIndex = (room)->leader;            \
        bro = room_entry(room, broIndex);         \
    }

/* The same, and the enemy turns to it. */
#define FACE_ABLE_BRO(room, enemy, bro, broIndex, dir8)                                   \
    {                                                                                     \
        FIND_ABLE_BRO(room, bro, broIndex);                                               \
        dir8 = vector_dir8_u16((bro)->posX - (enemy)->posX, (bro)->posY - (enemy)->posY); \
        if (dir8 != (enemy)->dir)                                                         \
            obj_set_dir(enemy, dir8);                                                     \
    }

/* Before a move to a target: keeps where it began and makes a relative target a place on the map. */
#define MOVE_FROM_HERE(enemy, mode, targetX, targetY)     \
    {                                                     \
        (enemy)->ai.moveFromX = TO_PIXELS((enemy)->posX); \
        (enemy)->ai.moveFromY = TO_PIXELS((enemy)->posY); \
        (enemy)->ai.moveFromZ = TO_PIXELS(OBJ_Z(enemy));  \
        if (mode == MOVE_RELATIVE)                        \
        {                                                 \
            targetX += (enemy)->posX;                     \
            targetY += (enemy)->posY;                     \
        }                                                 \
    }

#endif /* GUARD_ENEMY_ENEMY_MOTION_H */
