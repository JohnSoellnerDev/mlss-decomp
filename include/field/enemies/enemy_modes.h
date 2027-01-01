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

void laser_snifit_start_align(Room *room, Enemy *enemy, EnemySteps *steps);
void beanie_start_rest(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_notice(Room *room, Enemy *enemy, EnemySteps *steps);
void beanie_start_return(Room *room, Enemy *enemy, EnemySteps *steps);

void enemy_pick_wander_move(FieldObj *enemy, u16 side);
void enemy_pick_move_around(FieldObj *enemy, FieldObj *center);
void sworm_pick_spot(FieldObj *enemy, FieldObj *center);

void enemy_start_walk(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_start_straight_move(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);

void enemy_start_boomerang(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_start_accel_move(FieldObj *enemy, u8 mode, s32 targetX, s32 targetY);
void enemy_try_start_jump(FieldObj *enemy);
void enemy_try_start_swoop(FieldObj *enemy);

void enemy_walk_step(FieldObj *enemy);
void enemy_straight_move_step(FieldObj *enemy);
void enemy_boomerang_step(FieldObj *enemy);
void enemy_accel_move_step(FieldObj *enemy);
u32 enemy_pick_dir_to_bro(Room *room, Enemy *enemy);

void enemy_load_wander(Enemy *enemy, s16 index);
void enemy_load_packed_wander(Enemy *enemy, s16 index);
void sworm_load_orbit(FieldObj *enemy, s16 index);

bool enemy_check_move(Room *room, FieldObj *enemy);
bool enemy_on_buried_luigi(Room *room, FieldObj *enemy, u32 x, u32 y, u32 z);

void enemy_load_bob(FieldObj *enemy, s16 index);
void enemy_load_timer(FieldObj *enemy, s16 index);
void enemy_load_area_bytes(FieldObj *enemy, s16 index);
void enemy_load_area_tiles(FieldObj *enemy, s16 index);
void enemy_load_waits(FieldObj *enemy, s16 index);
void enemy_noop_1(void);
void enemy_noop_2(void);

void dry_bones_wait_then_run(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_bob_step(FieldObj *enemy);
void enemy_jump_step(FieldObj *enemy);
void enemy_noop_3(void);

void enemy_next_handler(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_run_until_ready(Room *room, Enemy *enemy);

void spiny_walker_enter(Room *room, Enemy *enemy);
void spiny_wanderer_enter(Room *room, Enemy *enemy);
void spiny_walker_start(Room *room, Enemy *enemy);
void spiny_wanderer_start(Room *room, Enemy *enemy);

void enemy_start_hop_around(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_move_around(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_circle(Room *room, Enemy *enemy);
void enemy_turn_hop(Room *room, Enemy *enemy, EnemySteps *steps);

void enemy_start_turn_hop(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_run_hopping(Room *room, Enemy *enemy);
void enemy_end_wait(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_wander_hop(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_run_bobbing(Room *room, Enemy *enemy);

void enemy_mode_spawner(Room *room, Enemy *enemy);
void enemy_mode_hop_around(Room *room, Enemy *enemy);
void enemy_mode_wander_around(Room *room, Enemy *enemy);
void enemy_mode_circle(Room *room, Enemy *enemy);
void enemy_mode_turn_hop(Room *room, Enemy *enemy);
void enemy_mode_wander_hop(Room *room, Enemy *enemy);
void enemy_mode_path_reversing(Room *room, Enemy *enemy);
void enemy_mode_path(Room *room, Enemy *enemy);
void enemy_mode_wander(Room *room, Enemy *enemy);

void dry_bones_wait_throw(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_dash(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_dash(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_wander_move(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_wander_move(Room *room, Enemy *enemy, EnemySteps *steps);
void enemy_start_random_move(Room *room, Enemy *enemy, EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_ENEMY_MODES_H */
