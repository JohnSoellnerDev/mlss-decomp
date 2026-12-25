#ifndef GUARD_FIELD_ENEMIES_ENEMY_MODES_H
#define GUARD_FIELD_ENEMIES_ENEMY_MODES_H

#include "global.h"
#include "script/conditions.h"
#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"

/* The sides of the area, in the order enemy_pick_wander_move tries them. */
enum Side
{
    SIDE_UP,
    SIDE_DOWN,
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_ANY = 0xFF /* one of those the move fits in */
};

void enemy_path_start_move_reversing(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_wander_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void laser_snifit_start_align(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void beanie_start_rest(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void laser_snifit_align(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void beanie_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_spawner_spawn(struct Room *room, struct FieldObj *enemy);

void enemy_pick_wander_move(struct FieldObj *enemy, u16 side);
void enemy_pick_path_point(struct FieldObj *enemy);
void enemy_pick_turn_move(struct FieldObj *enemy);
void enemy_pick_move_around(struct FieldObj *enemy, struct FieldObj *center);
void sworm_pick_spot(struct FieldObj *enemy, struct FieldObj *center);

void enemy_start_walk(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_start_straight_move(struct FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);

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

bool enemy_check_move(struct Room *room, struct FieldObj *enemy);
bool enemy_on_buried_luigi(struct Room *room, struct FieldObj *enemy, u32 x, u32 y, u32 z);
u32 hop_height(u32 frames, u32 dist, u32 height, u32 speed);
struct FieldObj *room_entry_or_bro(struct Room *room, u16 index);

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

void dry_bones_wait_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_wander_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_start_random_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

/* The bro an enemy goes for: the active one, or the leader if none is active. */
#define FIND_ABLE_BRO(room, bro, broIndex)        \
    {                                             \
        if (!room_find_able_bro(room, &broIndex)) \
            broIndex = (room)->leader;            \
        bro = room_entry(room, broIndex);         \
    }

/* Before a move to a target: keeps where it began and makes a relative target a place on the map. */
#define MOVE_FROM_HERE(enemy, mode, targetX, targetY)     \
    {                                                     \
        (enemy)->ai.moveFromX = TO_PIXELS((enemy)->posX); \
        (enemy)->ai.moveFromY = TO_PIXELS((enemy)->posY); \
        (enemy)->ai.moveFromZ = TO_PIXELS(OBJ_Z(enemy));  \
                                                          \
        if (mode == MOVE_RELATIVE)                        \
        {                                                 \
            targetX += (enemy)->posX;                     \
            targetY += (enemy)->posY;                     \
        }                                                 \
    }

#endif /* GUARD_FIELD_ENEMIES_ENEMY_MODES_H */
