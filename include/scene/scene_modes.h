#ifndef GUARD_SCENE_SCENE_MODES_H
#define GUARD_SCENE_SCENE_MODES_H

#include "global.h"
#include "stack_arg.h"

struct AnimActor;
struct AnimObj;
struct AnimSrc;
struct FieldObj;
struct Room;

/* Scene display modes, circle wipe, teardown, screen starts for party, flag, sign and battle, and the
 * camera and scroll code. */

void apply_display_state(struct Room *obj);
/* Old-style definition: callers pass the arguments as full words. */
void set_object_mode(struct Room *obj, u32 mode, u32 drawArgA, s32 drawArgB, s32 blockMaskLo,
                     s32 blockMaskHi);
/* Old-style definition: callers pass the arguments as full words. */
void object_setup_wipe(struct Room *obj, u32 mode, u32 duration, s32 x, s32 y);
u32 object_mode_check(struct Room *obj);
void object_teardown(struct Room *obj);
void object_start_kind(struct Room *obj);
void object_start_flag(struct Room *obj);
void object_start_sign(struct Room *obj);
void obj_start_scene_mode2(struct Room *obj);
void obj_reset_sprites_and_state(struct Room *obj, u32 mode, struct FieldObj *lead, struct FieldObj *other,
                                 ByteArg flag);
void obj_set_draw_attrs(struct Room *obj, s32 id, s32 index, s32 body, u32 start, u32 background, u32 music,
                        u32 staysAfterWin, u32 staysAfterFlight, u32 mayLose, u32 bro);
void obj_start_battle(struct Room *obj);
void draw_entity_sprite(struct Room *obj);
void obj_reinit(struct Room *obj, u16 id, s32 flag, u8 dir, s32 x, s32 y, s32 z, s32 zero, s32 w, s32 v,
                ByteArg f);
void scene_transition_step(struct Room *obj);
void update_entity_render(struct Room *obj);
void camera_track_entity(struct Room *obj, s32 idx, u32 snap);
void camera_update(struct Room *obj, s32 focus_idx);
void apply_anim_state(struct AnimActor *actor, struct AnimObj *obj, struct AnimSrc *src);
void sprites_obj_set_move_target(struct Room *obj, u32 mode, u32 relative, s32 targetX, s32 targetY,
                                 s32 speed);
void sprites_obj_step_move(struct Room *obj);
void apply_key_filter(struct Room *obj, u16 keepMask);
void free_slot_and_call_1588(s32 unused, u32 bank, u32 index, s32 slot);
void clear_obj_state_2f8(struct Room *obj);
u16 obj_has_pending_bits(struct Room *obj);
void entity_camera_offset(struct Room *obj, u32 index, s32 *screenX, s32 *screenY);
void clear_flags_f8_41(struct Room *obj);
void set_flag_f8_40(struct Room *obj);
void scene_end_begin(struct Room *scene);
void set_scene_flag_20(struct Room *obj);
void set_scene_loaded(struct Room *obj);
void start_battle_block(struct Room *obj);

#endif /* GUARD_SCENE_SCENE_MODES_H */
