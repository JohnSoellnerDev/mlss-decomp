#ifndef GUARD_ACTOR_COMPANION_ZONE_H
#define GUARD_ACTOR_COMPANION_ZONE_H

#include "global.h"

struct CompanionObj;
struct Enemy;
struct Room;

/* Companion objects that wander in their zone, play the run animation, jump, and spawn and return home. */

void zone_move_handler(struct Room *owner, struct CompanionObj *obj, u32 *slot);
void zone_entry_handler(struct Room *parent, struct Enemy *obj);
void enter_zone_move(s32 unused, struct Enemy *obj, void **handler_slot);
void enter_zone_entry(s32 unused, struct Enemy *obj, void **handler_slot);
void load_anim_tables_plain(struct Enemy *obj);
u32 obj_target_in_reach(struct Enemy *obj, struct Enemy *target);
void obj_seek_entry(struct Room *owner, struct Enemy *obj, void **slot);
void obj_run_step(void *owner, struct Enemy *obj, void **handler_slot);
void obj_after_run(struct Room *owner, struct Enemy *obj, void **slot);
void obj_init_from_link(struct Enemy *obj);
void obj_start_walk(struct Room *owner, struct Enemy *obj, u16 mode, u8 face_target);
void obj_place_linked(struct Enemy *obj, u8 alt);
u32 depth_scale_a(s16 depth);
u32 depth_scale_b(s16 depth);
u32 depth_scale_c(s16 depth);
u32 kind_value(s8 kind);
u32 obj_near(void *self, void *other);
void obj_init_ai(s32 unused, struct Enemy *obj);
void obj_halt(struct Enemy *obj, u8 entry);
u32 edge_facing_ok(struct Enemy *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX);
void obj_random_cell(struct Enemy *obj, s32 baseKind);
void zone_target_check(struct Enemy *parent, struct Enemy *obj, void **slot);
void obj_reset_home(void *parent, struct Enemy *obj);
void obj_deactivate(struct Enemy *obj);
void obj_load_kind_record(s32 unused, struct Enemy *obj, void **handler);
void obj_roll_spawn(s32 unused, struct Enemy *obj, void **slot);
void zone_start_move(void *parent, struct Enemy *obj, void **slot);
void zone_timer_step(void *parent, struct Enemy *obj, void **slot);
void spawn_small_handler(s32 unused0, s32 unused1, void **next);
void spawn_big_handler(s32 unused0, s32 unused1, void **slot);
void zone_pick_handler(void *owner, struct Enemy *obj, void **out);
void obj_jump_step(s32 unused, struct Enemy *obj, void **next);
void obj_apply_speed_xy(s32 unused, struct Enemy *obj);
void obj_air_step(s32 unused, struct Enemy *obj, void **next);

#endif /* GUARD_ACTOR_COMPANION_ZONE_H */
