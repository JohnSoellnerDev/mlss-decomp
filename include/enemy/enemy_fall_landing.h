#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct Room;

/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-frame
 * draw flags. */

void enemy_move_axis(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_fall_landing_step(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_hop_to_partner(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_state_step_xyz(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_update_draw_flags(struct Room *room, struct FieldObj *enemy);
void set_box_flag_1d8(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_start_fall(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void fall_landing_pick_1d8(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_seek_partner_axis(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);
void enemy_check_owner_box(struct Room *room, struct FieldObj *enemy);
void enemy_start_fall_alt(struct Room *room, struct FieldObj *enemy, EnemyFn *handler);

#endif /* GUARD_ENEMY_ENEMY_FALL_LANDING_H */
