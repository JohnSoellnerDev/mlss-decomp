#ifndef GUARD_ACTOR_COMPANION_ZONE_H
#define GUARD_ACTOR_COMPANION_ZONE_H

#include "global.h"

struct CompanionObj;
struct Obj;
struct Owner;
struct OwnerObj;

/* Companion objects that wander in their zone, play the run animation, jump, and spawn and return home. */

void zone_move_handler(struct OwnerObj *owner, struct CompanionObj *obj, u32 *slot);
void zone_entry_handler(struct Owner *parent, struct Obj *obj);
void enter_zone_move(s32 unused, struct Obj *obj, void **handler_slot);
void enter_zone_entry(s32 unused, struct Obj *obj, void **handler_slot);
void load_anim_tables_plain(struct Obj *obj);
u32 obj_target_in_reach(struct Obj *obj, struct Obj *target);
void obj_seek_entry(struct Owner *owner, struct Obj *obj, void **slot);
void obj_run_step(void *owner, struct Obj *obj, void **handler_slot);
void obj_after_run(struct Owner *owner, struct Obj *obj, void **slot);
void obj_init_from_link(struct Obj *obj);
void obj_start_walk(struct Owner *owner, struct Obj *obj, u16 mode, u8 face_target);
void obj_place_linked(struct Obj *obj, u8 alt);
u32 depth_scale_a(s16 depth);
u32 depth_scale_b(s16 depth);
u32 depth_scale_c(s16 depth);
u32 kind_value(s8 kind);
u32 obj_near(void *self, void *other);
void obj_init_ai(s32 unused, struct Obj *obj);
void obj_halt(struct Obj *obj, u8 entry);
u32 edge_facing_ok(struct Obj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX);
void obj_random_cell(struct Obj *obj, s32 baseKind);
void zone_target_check(struct Obj *parent, struct Obj *obj, void **slot);
void obj_reset_home(void *parent, struct Obj *obj);
void obj_deactivate(struct Obj *obj);
void obj_load_kind_record(s32 unused, struct Obj *obj, void **handler);
void obj_roll_spawn(s32 unused, struct Obj *obj, void **slot);
void zone_start_move(void *parent, struct Obj *obj, void **slot);
void zone_timer_step(void *parent, struct Obj *obj, void **slot);
void spawn_small_handler(s32 unused0, s32 unused1, void **next);
void spawn_big_handler(s32 unused0, s32 unused1, void **slot);
void zone_pick_handler(void *owner, struct Obj *obj, void **out);
void obj_jump_step(s32 unused, struct Obj *obj, void **next);
void obj_apply_speed_xy(s32 unused, struct Obj *obj);
void obj_air_step(s32 unused, struct Obj *obj, void **next);

#endif /* GUARD_ACTOR_COMPANION_ZONE_H */
