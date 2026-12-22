#ifndef GUARD_ENEMY_ENEMY_STATE_H
#define GUARD_ENEMY_ENEMY_STATE_H

#include "global.h"
#include "struct/enemy_fn.h"

struct FieldObj;
struct Room;

/* Enemy random-pose and wander choices and the first enemy state handlers. */

void obj_random_pose(struct Room *ctx, struct FieldObj *obj, EnemyFn *out);
void obj_pick_next_state(struct Room *ctx, struct FieldObj *obj, EnemyFn *handlers);
void obj_find_active_state(struct Room *ctx, struct FieldObj *obj, EnemyFn *out);
void obj_begin_glide(struct Room *ctx, struct FieldObj *obj, EnemyFn *handlers);
void obj_random_target_b(struct Room *owner, struct FieldObj *obj, EnemyFn *next);
void obj_move_to_target(struct Room *owner, struct FieldObj *obj, EnemyFn *out);
void obj_random_pose_short(struct Room *owner, struct FieldObj *obj, EnemyFn *out);
void obj_link_sprites(struct Room *owner, struct FieldObj *obj);
void obj_random_offset(struct FieldObj *obj, u16 side);
void obj_random_offset_step(struct FieldObj *obj);
void obj_random_facing_target(struct FieldObj *obj);
void obj_pick_move_vector(struct FieldObj *obj, struct FieldObj *center);
void obj_random_orbit_offset(struct FieldObj *obj, struct FieldObj *center);
void obj_start_move_to_target(struct FieldObj *obj, u8 mode, s32 targetX, s32 targetY);
void obj_start_move_quarter(struct FieldObj *obj, u8 mode, s32 targetX, s32 targetY);

#endif /* GUARD_ENEMY_ENEMY_STATE_H */
