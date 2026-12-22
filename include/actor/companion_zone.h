#ifndef GUARD_ACTOR_COMPANION_ZONE_H
#define GUARD_ACTOR_COMPANION_ZONE_H

#include "global.h"
#include "struct/enemy_fn.h"

struct FieldObj;
struct FieldObj;
struct Room;

/* Companion objects that wander in their zone, play the run animation, jump, and spawn and return home. */

void zone_move_handler(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void zone_entry_handler(struct Room *parent, struct FieldObj *obj);
void enter_zone_move(struct Room *unused, struct FieldObj *obj, EnemyFn *handler_slot);
void enter_zone_entry(struct Room *unused, struct FieldObj *obj, EnemyFn *handler_slot);
void load_anim_tables_plain(struct FieldObj *obj);
u32 obj_target_in_reach(struct FieldObj *obj, struct FieldObj *target);
void obj_seek_entry(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void obj_run_step(struct Room *owner, struct FieldObj *obj, EnemyFn *handler_slot);
void obj_after_run(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void obj_init_from_link(struct FieldObj *obj);
void obj_start_walk(struct Room *owner, struct FieldObj *obj, u16 mode, u8 face_target);
void obj_place_linked(struct FieldObj *obj, u8 alt);
u32 depth_scale_a(s16 depth);
u32 depth_scale_b(s16 depth);
u32 depth_scale_c(s16 depth);
u32 kind_value(s8 kind);
u32 obj_near(struct FieldObj *self, struct FieldObj *other);
void obj_init_ai(s32 unused, struct FieldObj *obj);
void obj_halt(struct FieldObj *obj, u8 entry);
u32 edge_facing_ok(struct FieldObj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX);
void obj_random_cell(struct FieldObj *obj, s32 baseKind);
void zone_target_check(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void obj_reset_home(void *parent, struct FieldObj *obj);
void obj_deactivate(struct FieldObj *obj);
void obj_load_kind_record(struct Room *unused, struct FieldObj *obj, EnemyFn *handler);
void obj_roll_spawn(struct Room *unused, struct FieldObj *obj, EnemyFn *slot);
void zone_start_move(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void zone_timer_step(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void spawn_small_handler(s32 unused0, s32 unused1, EnemyFn *next);
void spawn_big_handler(s32 unused0, s32 unused1, EnemyFn *slot);
void zone_pick_handler(struct Room *owner, struct FieldObj *obj, EnemyFn *out);
void obj_jump_step(struct Room *unused, struct FieldObj *obj, EnemyFn *next);
void obj_apply_speed_xy(struct Room *unused, struct FieldObj *obj);
void obj_air_step(struct Room *unused, struct FieldObj *obj, EnemyFn *next);

#endif /* GUARD_ACTOR_COMPANION_ZONE_H */
