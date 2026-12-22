#ifndef GUARD_SCENE_SCRIPT_OWNER_H
#define GUARD_SCENE_SCRIPT_OWNER_H

#include "global.h"

struct MenuScript;
struct ScriptThread;
struct TextHolder;
struct TileHeap;

/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

void owner_step(struct MenuScript *owner);
void text_bubble_show_at(struct MenuScript *owner, s32 x, s32 y, u32 arg);
struct TileHeap *owner_init_entry(struct MenuScript *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize,
                                  void *gfx, u16 bgArg, u32 timerTile, u8 timerPalette, u8 keep_slots);
void owner_tick_records(struct MenuScript *owner);
void owner_reset(struct MenuScript *owner);
void slot_load_object(struct MenuScript *owner, u32 index);
void slot_store_object(struct MenuScript *owner, u32 idx);
u32 record_advance(struct MenuScript *owner, struct ScriptThread *thread);
u32 record_dispatch(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_set_value(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_slot_value_by_kind(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_slot_op(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_slot_field(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_place_object(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_start_move_list(struct MenuScript *owner, struct ScriptThread *thread, s32 *data);
u32 cmd_set_position(struct MenuScript *owner, void *unused, u32 *data);
u32 cmd_place_sprite(struct MenuScript *owner, struct TextHolder *unused1, void *unused2, u32 *args);
u32 cmd_aux_entry(struct MenuScript *owner, void *unused, u32 *data);
u32 cmd_latch_when_ready(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_list_toggle(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_set_mode2_or_latch(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_start_move(struct MenuScript *owner, struct ScriptThread *thread, u32 *data);
u32 cmd_list_mode(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_set_mode_1(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_latch_when_free(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_push_handle(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_set_object_flags_list(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_set_obj_flags_list2(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_obj_op_ae49(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_place_slot_flags(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_set_pos_for_current(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_object_op_cur(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_place_obj_sync(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_place_obj_flags3(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_obj_setup_global(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_reset_next_record(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_set_slot_flag(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_find_record(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 key);
u32 cmd_set_next_flag4(struct MenuScript *owner, void *unused, u32 *cmd);
u32 run_record(struct MenuScript *owner, struct ScriptThread *thread);
void owner_release_handles(struct MenuScript *owner);
void clear_command_records(struct MenuScript *owner);
void tick_slot_timer(struct MenuScript *owner, struct ScriptThread *thread, u8 index);
void toggle_on_motion_done(struct MenuScript *owner, struct ScriptThread *thread, u8 slot);
u8 state_mode(struct MenuScript *owner);
void owner_stop(struct MenuScript *owner);
void clear_slot_marks(struct MenuScript *owner);
void owner_reset_commands(struct MenuScript *owner);
void begin_state_mode(struct MenuScript *owner, u32 pc);
void owner_clear_entries(struct MenuScript *owner);
void owner_destroy(struct MenuScript *owner, u32 arg);
struct MenuScript *owner_create(struct MenuScript *owner, u32 prio, const u8 *tag);

#endif /* GUARD_SCENE_SCRIPT_OWNER_H */
