#ifndef GUARD_EFFECT_EFFECT_STATE_H
#define GUARD_EFFECT_EFFECT_STATE_H

#include "global.h"

struct EntityPropCmd;
struct FieldObj;
struct FieldScript;
struct ReinitBlock;
struct ScriptTask;
struct ScriptThread;
struct VarDirCmd;

/* Effect-script state: starting and stepping effects, screen shake, motion slots and list-text placement. */

u32 place_list_text(struct ScriptTask *owner, void *unused, u32 *args);
u32 claim_effect_slot(struct ScriptTask *owner, void *unused, u32 *args);
u32 apply_anchor_command(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds);
u32 check_object_condition(struct ScriptTask *owner, struct ScriptThread *thread, u32 *cmds);
u32 apply_record_setting(void *unused0, void *unused1, u32 *cmds);
u32 entity_setup_set_flag_bit(struct ScriptTask *owner, void *unused, u32 *cmds);
u32 set_var_from_entry(struct ScriptTask *owner, struct ScriptThread *thread, s16 *cmd, u32 *vars);
u32 set_var_from_source(struct ScriptTask *owner, struct ScriptThread *thread, struct EntityPropCmd *cmd,
                        u32 *vars);
u32 set_state_rect(void *unused0, void *unused1, u32 *args);
u32 set_state_rect_ext(void *unused0, void *unused1, u32 *args);
u32 set_state_slot(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *cmds);
void step_object_effects(struct FieldScript *script);
struct FieldScript *init_effect_state(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag);
void update_object_effects(struct FieldScript *script);
void show_text_window(u32 unused, u16 y, u8 *text, u16 width);
void update_effect_slots(struct FieldScript *script);
void start_effect(struct FieldScript *script, u32 pc);
void register_effect_entry(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg, u8 stageMask,
                           u16 scriptId);
void update_setup_bg_layer(struct FieldScript *script, u16 screenOfs, u16 charOfs);
void reset_effect_state(struct FieldScript *script);
void update_object_states(struct FieldScript *script);
void step_bobbing_offset(struct FieldScript *script);
void advance_motion_slots(struct FieldScript *script);
void free_effect_state(struct FieldScript *script);
void init_effect_pool(struct FieldScript *script, u16 timerTile, u8 timerPalette);
void owner_table_apply_flags(struct FieldScript *script, u8 idx, u32 pc);
void start_effect_slot(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId);
void refresh_bg_layer(struct FieldScript *script);
void teardown_effect_task(struct FieldScript *script, u32 flags);
void step_status_1f8(struct FieldScript *script);
void task_slot_release(u8 *slot, u32 flags);
void *task_slot_attach(u8 *slot, u32 attach, u32 kind, const u8 *tag);
/* Sets bit 1 of the script record's flags at 0xA0: a move is running (apply_stage_command finishes it). */
void set_flag_a0_2(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 unused);
u32 dispatch_kind_handler(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                          u32 *block);
u32 clear_effect_bit_54a(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                         u32 *args);
u32 setup_effect_record(struct ScriptTask *owner, void *unused, s32 *args);
u32 set_var_from_halfwords(struct ScriptTask *owner, struct ScriptThread *thread, s16 *args, u32 *vars);
u32 set_var_from_point(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args, u32 *vars);
u32 cmd_set_var_direction(struct ScriptTask *owner, struct ScriptThread *thread, struct VarDirCmd *cmd,
                          u32 *vars);
u32 process_list_if_idle(struct ScriptTask *owner, void *unused, u32 *flag_ref);
u32 list_query_copy_word(struct ScriptTask *owner, struct ScriptThread *thread);
u32 list_probe_copy_word(struct ScriptTask *owner, struct ScriptThread *thread);
u32 obj_fc_command(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_mode_notify(struct ScriptTask *owner, void *unused, u32 *cmd);
u32 obj_list_command(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_mode_dispatch(struct ScriptTask *owner, struct ScriptThread *thread, s32 *cmd);
u32 obj_bit4_copy_word(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args);
u32 obj_set_bit0_208(struct ScriptTask *owner, void *unused, u32 *flag);
u32 obj_status_check_copy(void *unused0, struct ScriptThread *thread, u32 *args);
u32 scene_mode_command(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_12c_command(struct ScriptTask *owner, void *unused, s32 *args);
u32 obj_fc_state_command(struct ScriptTask *owner, void *unused, s32 *args);
u32 obj_mode_check_copy(struct ScriptTask *owner, struct ScriptThread *thread);
u32 set_object_mode_block(struct ScriptTask *owner, void *unused, u32 *block);
u32 set_object_mode_limit(struct ScriptTask *owner, void *unused, u32 *block);
u32 obj_display_command(struct ScriptTask *owner, void *unused, u32 *args);
u32 obj_set_bit2_f9(struct ScriptTask *owner, void *unused, u32 *args);
u32 set_flag_from_row(void *unused0, void *unused1, s32 *args);
u32 effect_idle_copy_word(void *unused, struct ScriptThread *thread, u32 *args);
u32 effect_flag_55f_set(void *unused0, void *unused1, u32 *args);
u32 call_table_two_bytes(struct ScriptTask *owner, void *unused, u8 *args);
u32 call_table_byte(struct ScriptTask *owner, void *unused, u8 *args);
u32 call_table_half_a(struct ScriptTask *owner, void *unused, u16 *args);
u32 call_table_half_b(struct ScriptTask *owner, void *unused, u16 *args);
u32 find_motion_slot(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
u32 start_move_to_target(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args);
u32 write_packed_entry(struct ScriptTask *owner, void *unused, s32 *args);
u32 start_move_params(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args);
u32 reinit_object_block(struct ScriptTask *owner, void *unused, struct ReinitBlock *block);
u32 reinit_object_block_scaled(struct ScriptTask *owner, void *unused, struct ReinitBlock *block);
u32 store_param_block(void *unused0, struct FieldObj *ent, void *unused2, u32 *block);
u32 store_scaled_pair(void *unused0, struct FieldObj *ent, void *unused2, u32 *block);
u32 obj_flags_command(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, s32 *args);
u32 set_move_params_block(void *unused0, struct FieldObj *obj, void *unused2, s32 *block);
u32 set_motion_channels(void *unused0, struct FieldObj *obj, void *unused2, s32 *block);
u32 obj_top_bit_check(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args);
u32 obj_top_bit_store(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *block);
u32 obj_motion_command(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
u32 probe_object_entry(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                       s32 *block);
u32 place_object_track(struct ScriptTask *owner, struct FieldObj *entity, void *unused2, s32 *block);
u32 place_object_scaled(struct ScriptTask *owner, struct FieldObj *obj, void *unused2, s32 *block);
u32 probe_object_entry_plain(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                             s32 *block);
u32 unpack_and_set_flags(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *block);
u32 scale_and_probe_block(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                          s32 *block);

#endif /* GUARD_EFFECT_EFFECT_STATE_H */
