#ifndef GUARD_SCRIPT_SLOT_CMDS_H
#define GUARD_SCRIPT_SLOT_CMDS_H

#include "global.h"

struct Cmd;
struct Owner;
struct ScriptSlot;
struct ScriptThread;
struct SlotActionCmd;
struct SlotActionWaitCmd;
struct SlotRecordCmd;
struct SlotReloadCmd;
struct SlotStateCmd;

/* Script commands that move, set, release and spawn the sprite slots of an owner. */

u32 entry_flag_store(struct Owner *owner, void *unused, u32 *cmd);
u32 owner_entry_cmds_cmd_slot_set_motion(struct Owner *owner, struct ScriptSlot *obj, struct Cmd *cmd);
u32 cmd_slot_set_position(struct Owner *owner, u32 unused, struct Cmd *cmd);
u32 cmd_slot_set_step(struct Owner *owner, void *dst, s32 *args);
u32 cmd_copy_slot_flag(struct Owner *owner, u32 *jump, u32 *args);
u32 cmd_slot_restart(struct Owner *owner, struct ScriptSlot *dst, struct Cmd *cmd);
u32 cmd_slot_set_object_state(struct Owner *owner, void *dst, struct SlotStateCmd *cmd);
u32 cmd_slot_set_flags(struct Owner *owner, void *unused, struct SlotActionCmd *cmd);
u32 cmd_slot_apply_state(struct Owner *owner, void *script, struct SlotActionWaitCmd *cmd);
u32 cmd_slot_reset_record(struct Owner *owner, void *dst, struct SlotRecordCmd *cmd);
u32 cmd_slot_set_record_state(struct Owner *owner, u8 *dst, struct Cmd *cmd);
u32 cmd_slot_reload_object(struct Owner *owner, void *unused, struct Cmd *cmd);
u32 cmd_slot_set_cmd_state(struct Owner *owner, u8 *script, struct SlotStateCmd *cmd);
u32 cmd_slot_reload_flagged(struct Owner *owner, void *unused, struct SlotReloadCmd *cmd);
u32 cmd_slot_mode_owner(struct Owner *owner, void *unused, struct Cmd *cmd);
u32 cmd_slot_mode_cmd(struct Owner *owner, void *unused, s32 *args);
u32 cmd_slot_copy_tile(struct Owner *owner, struct ScriptSlot *dst, struct Cmd *cmd);
u32 cmd_set_var_distance(struct Owner *owner, u8 *thread, struct Cmd *cmd, u8 *frame);
u32 cmd_set_var_from_source(struct Owner *owner, u8 *thread, struct Cmd *cmd, u8 *frame);
u32 cmd_set_var_from_slot_field(struct Owner *owner, u8 *dst, s32 *cmd, u8 *extra);
u32 cmd_slot_set_field(u32 unused0, u32 unused1, u32 *cmd);
u32 cmd_slot_link_list(u32 unused0, u32 unused1, u32 *cmd);
u32 slot_cmds_cmd_slot_set_motion(u32 unused0, u32 unused1, u32 *args);
u32 cmd_slot_spawn_a(struct Owner *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_spawn_b(struct Owner *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_release(u32 unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_move_step(u32 unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_set_bits(u32 unused0, u32 unused1, u32 *cmd);
u32 cmd_slot_set_bit_pair(u32 unused0, u8 *dst, u32 *cmd);
u32 cmd_world_slot(u32 unused0, u32 unused1, u32 *cmd);
u32 cmd_slot_table(u32 unused0, u32 unused1, u32 *cmd);
u32 slot_follow_source(struct Owner *owner, u8 *obj, u32 *cmd);
u32 cmd_set_ctx_fields(struct Owner *owner, u8 *unused, s32 *args);
u32 cmd_world_scroll(u32 unused0, u8 *obj, u32 *cmd);
u32 cmd_set_scroll(u32 unused0, u8 *obj, u32 *cmd);
u32 cmd_flags_show(u32 unused0, u32 unused1, u32 *cmd);
u32 list_slot_ops_cmd_world_mode(u32 unused0, u32 unused1, s32 *cmd);
u32 draw_list_item(u8 *owner, u32 unused1, u32 unused2, u32 *data);
u32 cmd_spawn_item(u8 *owner, u32 unused, s32 *args);
void refresh_slot_view(void *unused0, s16 idx);
void slot_apply_anim(void *unused0, s16 idx);
void slot_reload_record(void *unused0, s32 idx, s32 record);

#endif /* GUARD_SCRIPT_SLOT_CMDS_H */
