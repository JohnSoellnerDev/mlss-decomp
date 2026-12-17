#ifndef GUARD_ENEMY_ENEMY_STATE_H
#define GUARD_ENEMY_ENEMY_STATE_H

#include "global.h"

struct Enemy;
struct Owner;

/* Enemy random-pose and wander choices and the first enemy state handlers. */

void obj_random_pose(void *ctx, struct Enemy *obj, u32 *out);
void obj_pick_next_state(void *ctx, struct Enemy *obj, u32 *handlers);
void obj_find_active_state(void *ctx, struct Enemy *obj, u32 *out);
void obj_begin_glide(void *ctx, struct Enemy *obj, u32 *handlers);
void obj_random_target_b(struct Owner *owner, struct Enemy *obj, u32 *next);
void obj_move_to_target(struct Owner *owner, struct Enemy *obj, u32 *out);
void obj_random_pose_short(struct Owner *owner, struct Enemy *obj, u32 *out);
void obj_link_sprites(struct Owner *owner, struct Enemy *obj);
void obj_random_offset(struct Enemy *obj, u16 side);
void obj_random_offset_step(struct Enemy *obj);
void obj_random_facing_target(struct Enemy *obj);
void obj_pick_move_vector(struct Enemy *obj, struct Enemy *center);
void obj_random_orbit_offset(struct Enemy *obj, struct Enemy *center);
void obj_start_move_to_target(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY);
void obj_start_move_quarter(struct Enemy *obj, u8 mode, s32 targetX, s32 targetY);

#endif /* GUARD_ENEMY_ENEMY_STATE_H */
