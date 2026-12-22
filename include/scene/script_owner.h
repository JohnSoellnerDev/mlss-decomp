#ifndef GUARD_SCENE_SCRIPT_OWNER_H
#define GUARD_SCENE_SCRIPT_OWNER_H

#include "global.h"

struct CmdRec;
struct Owner;
struct ScriptObj;
struct ScriptThread;
struct SlotTimer;

/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

void owner_step(struct Owner *owner);
void text_bubble_show_at(struct Owner *owner, s32 x, s32 y, u32 arg);
u32 owner_init_entry(u8 *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, void *gfx, u16 bgArg,
                     u32 curWord20, u8 curMid4, u8 keep_slots);
void owner_tick_records(struct Owner *owner);
void owner_reset(struct Owner *owner);
void slot_load_object(struct Owner *owner, u32 index);
void slot_store_object(struct Owner *owner, u32 idx);
u32 record_advance(struct Owner *owner, struct ScriptThread *thread);
u32 record_dispatch(u8 *owner, u8 *rec, u32 *args);
u32 cmd_set_value(struct Owner *owner, struct CmdRec *rec, u32 *args, u8 cur);
u32 cmd_slot_value_by_kind(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_slot_op(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_slot_field(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_place_object(struct Owner *owner, u32 a2, u32 *args);
u32 cmd_start_move_list(struct Owner *owner, struct CmdRec *rec, s32 *data);
u32 cmd_set_position(struct Owner *owner, u32 unused, u32 *data);
u32 cmd_place_sprite(struct Owner *owner, u32 unused1, u32 unused2, u32 *args);
u32 cmd_aux_entry(struct Owner *owner, u32 unused, u32 *data);
u32 cmd_latch_when_ready(struct Owner *owner, u32 *cmd);
u32 cmd_list_toggle(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_set_mode2_or_latch(struct Owner *owner, u32 *cmd);
u32 cmd_start_move(struct Owner *owner, struct CmdRec *rec, u32 *data);
u32 cmd_list_mode(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_set_mode_1(struct Owner *owner, u32 rec, u32 *args);
u32 cmd_latch_when_free(struct Owner *owner, u32 *rec);
u32 cmd_push_handle(struct Owner *owner, u32 unused, u32 *args);
u32 cmd_set_object_flags_list(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_set_obj_flags_list2(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_obj_op_ae49(struct Owner *owner, struct ScriptObj *rec, u32 *cmd);
u32 cmd_place_slot_flags(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_set_pos_for_current(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_object_op_cur(struct Owner *owner, struct ScriptObj *rec, u32 *cmd);
u32 cmd_place_obj_sync(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_place_obj_flags3(struct Owner *owner, struct ScriptObj *rec, u32 *cmd);
u32 cmd_obj_setup_global(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_reset_next_record(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_set_slot_flag(struct Owner *owner, u32 unused, u32 *cmd);
u32 cmd_find_record(struct Owner *owner, u32 *cmd, u32 *args, u8 key);
u32 cmd_set_next_flag4(struct Owner *owner, u32 unused, u32 *cmd);
u32 run_record(struct Owner *owner, u8 *rec);
void owner_release_handles(struct Owner *owner);
void clear_command_records(struct Owner *owner);
void tick_slot_timer(struct Owner *owner, struct SlotTimer *timer, u8 index);
void toggle_on_motion_done(struct Owner *owner, u8 *thread, u8 slot);
u8 state_mode(struct Owner *owner);
void owner_stop(struct Owner *owner);
void clear_slot_marks(struct Owner *owner);
void owner_reset_commands(struct Owner *owner);
void begin_state_mode(struct Owner *owner, u32 arg);
void owner_clear_entries(struct Owner *owner);
void owner_destroy(struct Owner *owner, u32 arg);
struct Owner *owner_create(struct Owner *owner, u32 prio, u8 *arg);

#endif /* GUARD_SCENE_SCRIPT_OWNER_H */
