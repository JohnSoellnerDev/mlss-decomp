#ifndef GUARD_FIELD_OBJ_FLAGS_H
#define GUARD_FIELD_OBJ_FLAGS_H

#include "global.h"

struct FieldObj;

/* Field object flag, id and move-parameter setters, sprite entry allocation, link fields and constructor
 * defaults. */

void obj_set_sprite_link(struct FieldObj *obj, u32 linked);
void obj_set_active(struct FieldObj *obj, u32 on);
void obj_mark_dirty(struct FieldObj *obj);
void obj_set_sub_1f_bits(struct FieldObj *obj, u32 low, u32 high);
void obj_set_table_id(struct FieldObj *obj, u8 tableIdx);
void obj_set_table_id_flag7(struct FieldObj *obj, u8 idx);
void obj_set_stage(struct FieldObj *obj, u8 stage);
/* Old-style definition: callers pass the arguments as full words. */
void flags_obj_set_mode(struct FieldObj *obj, s8 mode);
void obj_refresh_sub_attr(struct FieldObj *obj);
void set_half_23e(struct FieldObj *obj, s16 speed);
void obj_clear_flags_2b6_30(struct FieldObj *obj);
void obj_clear_flags_2b6_0c(struct FieldObj *obj);
void obj_clear_flags_2b6_03(struct FieldObj *obj);
void obj_clear_flags_2b5_c0(struct FieldObj *obj);
/* Stops the horizontal scale tween */
void obj_clear_flags_2b5_30(struct FieldObj *obj);
u8 obj_flags_2b6_30_set(struct FieldObj *obj);
s32 obj_flags_2b6_0c_set(struct FieldObj *obj);
s32 obj_flags_2b6_03_set(struct FieldObj *obj);
u8 obj_flags_2b5_c0_set(struct FieldObj *obj);
/* Nonzero while the horizontal scale tween runs */
u8 obj_scale_x_tween_running(struct FieldObj *obj);
/* Old-style definition: callers pass the arguments as full words. */
u32 obj_set_move_params(struct FieldObj *obj, u32 mode, s32 angleArg, s32 dir, s32 stepOrFramesArg);
u8 flag_2b5_bit3(struct FieldObj *obj);
void obj_set_move(struct FieldObj *obj, u32 mode, u32 value);
void obj_set_limit(struct FieldObj *obj, s32 limit);
u8 obj_flags_2b5_07_set(struct FieldObj *obj);
void obj_set_motion_mode(struct FieldObj *obj, u32 mode);
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b);
void obj_update_link_pos(struct FieldObj *obj, struct FieldObj **list, u8 idx);
void obj_reset_link_fields(struct FieldObj *obj);
void obj_entry_activate(struct FieldObj *obj);
void obj_entry_release(struct FieldObj *obj);
void obj_release_entry(struct FieldObj *obj, u8 restorePalette);
void obj_alloc_entry(struct FieldObj *obj, u8 mode);
void obj_request_entry(struct FieldObj *obj, u32 spriteKey);
u32 obj_angle_to_saved_pos(struct FieldObj *obj);
void obj_reset_move_state(struct FieldObj *obj);
void obj_set_motion_params(struct FieldObj *obj, u16 speed, u32 airSpeed, u32 jumpSpeed, u32 gravity);
void obj_set_or_add_pos(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 copyPos, u32 addOffset);
void obj_sync_sprite_link(struct FieldObj *obj);
void obj_set_base_table(struct FieldObj *obj, u32 flags);
struct FieldObj *obj_init_defaults(struct FieldObj *obj, s32 def, u32 index);
void obj_select_state_code(struct FieldObj *obj, u32 mode);
void obj_store_attrs(struct FieldObj *obj);
void obj_place_sprite(struct FieldObj *obj, u16 camX, u16 camY, void *objs);
void init_pos_obj_refresh_sprite(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table);
void obj_copy_sprite_attrs(struct FieldObj *obj);
void obj_sub_frame_update(struct FieldObj *obj, u8 force);
void obj_set_id(struct FieldObj *obj, u16 spriteId);
void flags_obj_update_stage(struct FieldObj *obj, u8 switchStage);
void obj_enter_stage4(struct FieldObj *obj);
void obj_update_stage3_id(struct FieldObj *obj);
void obj_enter_stage4_slot(struct FieldObj *obj, u8 flag);
void obj_enter_stage4_aux(struct FieldObj *obj);
void obj_enter_stage3_unlink(struct FieldObj *obj);
void obj_setup_aux_sprite(struct FieldObj *obj, u32 offsetSet);
void obj_setup_aux_1045(struct FieldObj *obj);
void obj_setup_aux_1054(struct FieldObj *obj);
void obj_setup_aux_8004(struct FieldObj *obj);
void attach_sprite_setup(struct FieldObj *obj);
void attach_sprite_mode(struct FieldObj *obj, u32 mode, u32 anim);
void obj_set_slot_value(struct FieldObj *unit, u32 value);

#endif /* GUARD_FIELD_OBJ_FLAGS_H */
