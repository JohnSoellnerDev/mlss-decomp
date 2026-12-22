#ifndef GUARD_SCRIPT_SLOT_VALUES_H
#define GUARD_SCRIPT_SLOT_VALUES_H

#include "global.h"

struct Actor;
struct ActorPart;
struct BattleThread;
struct ScriptThread;
struct BattleScript;
struct BattleScript;
struct SubStartCmd;
struct TaskObj;
struct World;

/* Reads and writes slot values and positions for scripts, plus world flags and item rewards. */

void slot_set_value(void *unused0, s16 idx, u32 value, u8 mode);
s32 slot_get_field(void *unused0, s16 slotIdx, s32 field);
u32 world_frame_index(struct BattleScript *owner);
u32 world_frame_index_b(struct BattleScript *owner);
u32 apply_slot_reward(u16 id, u16 amount);
u32 change_item_count(u8 index, s16 amount);
void record_slot_hit(struct ActorPart *slot, struct World *world);
void set_cur_flags_pending(u32 bits);
void clear_cur_flags(u32 bits);
void set_cur_flags(u32 bits);
void set_cur_flags_both(u32 bits);
void set_world_flag0(u8 active);
void slot_start_motion(s16 index, u8 refresh_ring);
void slot_set_timer(s16 index, u32 timer);
void slot_set_vec(s32 idx, s32 x, s32 y, s32 z, s32 flag);
void obj_task_attach(struct ActorPart *obj);
void obj_task_attach_idx(struct ActorPart *obj);
u32 slot_widest_span(void *unused0, s32 threshold);
u32 slot_find_min_key(void *unused0, s32 threshold);
u32 slot_find_max_key(void *unused0, s32 threshold);
void slot_read_pos(void *unused0, s16 idx, s16 *outX, s16 *outY, s16 *outZ);
void slot_set_pos_rel(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_pos_abs(void *unused0, s16 idx, s32 x, s32 y, s32 z);
void slot_set_flag6(void *unused0, s32 idx, s32 flag);
void slot_set_bias(void *unused0, s32 idx, s32 bias);
void slot_pos_offset(void *unused0, s16 idx, s32 *outX, s32 *outY, s32 *outZ);
u32 ring_find_entry(struct BattleScript *script, struct ScriptThread *thread, u32 *keyPtr);
u32 ring_release_key(struct BattleScript *script, void *unused1, u32 *key);
u32 cmd_mode_switch(void *unused0, void *unused1, u32 *cmd);
u32 world_state_copy(void *unused0, struct ScriptThread *thread);
u32 cmd_sub_start_ext(void *unused0, void *unused1, struct SubStartCmd *cmd);
u32 cmd_sub_start(void *unused0, void *unused1, struct SubStartCmd *cmd);
u32 owner_state_copy(struct BattleScript *owner, struct ScriptThread *thread);
u32 owner_state_set(struct BattleScript *owner, void *unused);
u32 cmd_slot_place(void *unused0, void *unused1, s32 *args);
u32 cmd_slot_start_table(void *owner, void *rec, s32 *args);
u32 cmd_noop(void *unused0, void *unused1, u32 *args);
u32 busy_state_copy(void *unused0, struct ScriptThread *thread);
u32 cmd_world_set_byte350(void *unused0, void *unused1, u32 *block);
u32 cmd_effect_set(void *unused0, void *unused1, u32 *block);
u32 cmd_obj_flags(void *unused0, struct BattleThread *thread, u32 *args);
u32 cmd_world_bits318(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_offset_row(void *unused0, void *unused1, u32 *args);
u8 cmd_slot_copy_pos(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_ring_pos(void *unused0, void *unused1, u32 *block);
u32 buf_obj_call_if_state(void *unused0, void *unused1, s32 *p);
u32 cmd_call_ca04(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_flag_20(void *obj, void *unused, u32 *args);
u32 cmd_slot_set_fields(struct BattleScript *obj, void *unused, u32 *p);
u32 obj_slot_set_fields(struct BattleScript *owner, struct BattleThread *thread, u32 *args);
u32 cmd_call_cf0(void *obj, void *unused, s32 *args);
u32 cmd_obj_chain(struct BattleScript *owner, struct BattleThread *thread, u32 *args);
u32 cmd_world_flag_2b4(void *obj, void *unused, u32 *args);
u32 cmd_key_word(void *obj, void *unused, u32 *args);
u32 cmd_swap_slots(void *obj, void *unused, u32 *args);
u32 world_cmds_cmd_world_mode(void *obj, void *unused, u32 *args);
u32 cmd_effect_mode(void *obj, void *unused, u32 *args);
u8 cmd_reward_or_update(struct BattleScript *obj, struct ScriptThread *thread, u32 *cmd, u32 *vars);
u32 cmd_find_slot_set_var(struct BattleScript *obj, struct BattleThread *thread, s16 *rec, u32 *vars);
u32 cmd_slot_get_set_var(struct BattleScript *obj, struct BattleThread *thread, s16 *args, u32 *vars);
u32 cmd_flag_op(struct BattleScript *obj, struct ScriptThread *thread, u32 *p);
u32 cmd_world_flag_2f8(void *obj, void *unused, u32 *args);
u32 cmd_slot_refresh(struct BattleScript *obj, void *unused, s16 *args);
u32 cmd_slot_shift_pos(struct BattleScript *obj, void *unused, s32 *args);
u32 cmd_slot_resync_pos(struct BattleScript *obj, void *unused, s16 *args);

#endif /* GUARD_SCRIPT_SLOT_VALUES_H */
