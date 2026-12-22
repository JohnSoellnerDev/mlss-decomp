#ifndef GUARD_ENEMY_ENEMY_STATE_H
#define GUARD_ENEMY_ENEMY_STATE_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* Starts of enemy states that begin with a random choice: where to wander, when to rest. */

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

#endif /* GUARD_ENEMY_ENEMY_STATE_H */
