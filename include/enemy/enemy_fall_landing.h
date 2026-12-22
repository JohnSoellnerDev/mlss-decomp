#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"
#include "struct/enemy_fn.h"

struct FieldObj;
struct Room;

/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-frame
 * draw flags. */

void enemy_move_axis(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_fall_landing_step(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_hop_to_partner(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_state_step_xyz(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_update_draw_flags(struct Room *owner, struct FieldObj *ent);
void set_box_flag_1d8(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_start_fall(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void fall_landing_pick_1d8(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_seek_partner_axis(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void enemy_check_owner_box(struct Room *owner, struct FieldObj *ent);
void enemy_start_fall_alt(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);

#endif /* GUARD_ENEMY_ENEMY_FALL_LANDING_H */
