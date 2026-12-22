#ifndef GUARD_EFFECT_EFFECT_STATE_H
#define GUARD_EFFECT_EFFECT_STATE_H

#include "global.h"

struct EntityPropCmd;
struct ObjEntry;
struct OwnerObj;
struct ReinitBlock;
struct VarDirCmd;

/* Effect-script state: starting and stepping effects, screen shake, motion slots and list-text placement. */

u32 place_list_text(struct OwnerObj *owner, void *unused, u32 *args);
u32 claim_effect_slot(u8 *owner, void *unused, u32 *args);
u32 apply_anchor_command(u8 *owner, u8 *script, u32 *cmds);
u32 check_object_condition(u8 *owner, u32 *next, u32 *cmds);
u32 apply_record_setting(void *unused0, void *unused1, u32 *cmds);
u32 entity_setup_set_flag_bit(u8 *owner, void *unused, u32 *cmds);
u32 set_var_from_entry(u8 *owner, u8 *thread, s16 *cmd, u8 *vars);
u32 set_var_from_source(u8 *owner, u8 *dst, struct EntityPropCmd *cmd, u8 *vars);
u32 set_state_rect(void *unused0, void *unused1, u32 *args);
u32 set_state_rect_ext(void *unused0, void *unused1, u32 *args);
u32 set_state_slot(u8 *owner, u8 *obj, u8 *thread, u32 *cmds);
void step_object_effects(u8 **obj);
u8 *init_effect_state(u8 *self, u32 inCharge, u32 kind, u8 *data);
void update_object_effects(u8 **obj);
void show_text_window(u32 unused, u16 y, u8 *text, u16 width);
void update_effect_slots(u8 **task);
void start_effect(u8 **task, u32 script);
void register_effect_entry(u32 *owner, u8 memberIdx, u32 script, u8 stage, u8 varArg, u8 stageMask,
                           u16 scriptId);
void update_setup_bg_layer(u32 unused, u16 screenOfs, u16 charOfs);
void reset_effect_state(void *effect);
void update_object_states(u8 **task);
void step_bobbing_offset(u8 **task);
void advance_motion_slots(u8 **task);
void free_effect_state(void *p);
void init_effect_pool(u32 unused, u16 value, u8 flags);
void owner_table_apply_flags(u8 **owner, u8 idx, u32 arg);
void start_effect_slot(u32 *owner, u32 script, u8 arg, u16 scriptId);
void refresh_bg_layer(u32 arg);
void teardown_effect_task(u8 *handle, u32 flags);
void step_status_1f8(struct OwnerObj **self);
void task_slot_release(u8 *slot, u32 flags);
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, u8 *data);
/* Sets bit 1 of the script record's flags at 0xA0: a move is running (apply_stage_command finishes it). */
void set_flag_a0_2(void *owner, void *ent, u8 *rec, u32 unused);
u32 dispatch_kind_handler(struct OwnerObj *owner, u32 value, u32 *dst, u32 *block);
u32 clear_effect_bit_54a(void *owner, void *ent, void *thread, u32 *args);
u32 setup_effect_record(struct OwnerObj *owner, void *unused, s32 *args);
u32 set_var_from_halfwords(struct OwnerObj *owner, u8 *dst, s16 *args, u8 *value);
u32 set_var_from_point(struct OwnerObj *owner, u8 *thread, s32 *args, u8 *state);
u32 cmd_set_var_direction(struct OwnerObj *owner, u8 *dst, struct VarDirCmd *cmd, u8 *var_mid);
u32 process_list_if_idle(struct OwnerObj *owner, void *unused, u32 *flag_ref);
u32 list_query_copy_word(struct OwnerObj *owner, u32 *record);
u32 list_probe_copy_word(struct OwnerObj *owner, u32 *dst);
u32 obj_fc_command(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_mode_notify(struct OwnerObj *owner, void *unused, u32 *cmd);
u32 obj_list_command(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_mode_dispatch(struct OwnerObj *owner, u32 *out, s32 *cmd);
u32 obj_bit4_copy_word(struct OwnerObj *owner, u32 *out, u32 *args);
u32 obj_set_bit0_208(struct OwnerObj *owner, void *unused, u32 *flag);
u32 obj_status_check_copy(void *unused0, u32 *dst, u32 *args);
u32 scene_mode_command(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_12c_command(struct OwnerObj *owner, void *unused, s32 *args);
u32 obj_fc_state_command(struct OwnerObj *owner, void *unused, s32 *args);
u32 obj_mode_check_copy(struct OwnerObj *owner, u32 *args);
u32 set_object_mode_block(struct OwnerObj *owner, void *unused, u32 *block);
u32 set_object_mode_limit(struct OwnerObj *owner, void *unused, u32 *block);
u32 obj_display_command(struct OwnerObj *owner, void *unused, u32 *args);
u32 obj_set_bit2_f9(struct OwnerObj *owner, void *unused, u32 *args);
u32 set_flag_from_row(void *unused0, void *unused1, s32 *args);
u32 effect_idle_copy_word(void *unused, u32 *dst, u32 *args);
u32 effect_flag_55f_set(void *unused0, void *unused1, u32 *args);
u32 call_table_two_bytes(struct OwnerObj *owner, void *unused, u8 *args);
u32 call_table_byte(struct OwnerObj *owner, void *unused, u8 *args);
u32 call_table_half_a(struct OwnerObj *owner, void *unused, u16 *args);
u32 call_table_half_b(struct OwnerObj *owner, void *unused, u16 *args);
u32 find_motion_slot(void *unused, u8 *obj, u32 *dst);
u32 start_move_to_target(struct OwnerObj *owner, u8 *thread, s32 *args);
u32 write_packed_entry(struct OwnerObj *owner, void *unused, s32 *args);
u32 start_move_params(struct OwnerObj *owner, u8 *rec, s32 *args);
u32 reinit_object_block(struct OwnerObj *owner, void *unused, struct ReinitBlock *block);
u32 reinit_object_block_scaled(struct OwnerObj *owner, void *unused, struct ReinitBlock *block);
u32 store_param_block(void *unused0, u8 *ent, void *unused2, u32 *block);
u32 store_scaled_pair(void *unused0, u8 *ent, void *unused2, u32 *block);
u32 obj_flags_command(void *owner, void *ent, u32 *thread, s32 *args);
u32 set_move_params_block(void *unused0, void *obj, void *unused2, s32 *block);
u32 set_motion_channels(void *unused0, void *obj, void *unused2, s32 *block);
u32 obj_top_bit_check(struct OwnerObj *owner, u32 *dst, u32 *args);
u32 obj_top_bit_store(void *unused0, struct ObjEntry *obj, u32 *dst, u32 *block);
u32 obj_motion_command(void *unused0, void *obj, void *thread, u32 *args);
u32 probe_object_entry(struct OwnerObj *owner, void *ent, void *rec, s32 *block);
u32 place_object_track(struct OwnerObj *owner, void *entity, void *unused2, s32 *block);
u32 place_object_scaled(struct OwnerObj *owner, u8 *obj, void *unused2, s32 *block);
u32 probe_object_entry_plain(struct OwnerObj *owner, void *ent, void *rec, s32 *block);
u32 unpack_and_set_flags(struct OwnerObj *owner, void *obj, void *third, s32 *block);
u32 scale_and_probe_block(struct OwnerObj *owner, void *obj, void *rec, s32 *block);

#endif /* GUARD_EFFECT_EFFECT_STATE_H */
