#ifndef GUARD_SCRIPT_SLOT_CMDS_H
#define GUARD_SCRIPT_SLOT_CMDS_H

#include "global.h"

struct BattleScript;
struct ScriptThread;
struct SlotActionCmd;
struct SlotActionWaitCmd;
struct SlotRecordCmd;
struct SlotReloadCmd;
struct SlotStateCmd;
struct SlotAnimStateCmd;
struct SlotAnimReloadCmd;
struct SlotMoveCmd;
struct SlotPosCmd;
struct DistanceVarCmd;
struct SourceVarCmd;

/* Script commands that move, set, release and spawn the sprite slots of an owner. */

u32 entry_flag_store(struct BattleScript *owner, void *unused, u32 *cmd);
u32 owner_entry_cmds_cmd_slot_set_motion(struct BattleScript *owner, struct ScriptThread *thread,
                                         struct SlotMoveCmd *cmd);
u32 cmd_slot_set_position(struct BattleScript *owner, void *unused, struct SlotPosCmd *cmd);
u32 cmd_slot_set_step(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_copy_slot_flag(struct BattleScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_slot_restart(struct BattleScript *owner, struct ScriptThread *thread, s16 *args);
u32 cmd_slot_set_object_state(struct BattleScript *owner, struct ScriptThread *thread,
                              struct SlotStateCmd *cmd);
u32 cmd_slot_set_flags(struct BattleScript *owner, void *unused, struct SlotActionCmd *cmd);
u32 cmd_slot_apply_state(struct BattleScript *owner, struct ScriptThread *thread,
                         struct SlotActionWaitCmd *cmd);
u32 cmd_slot_reset_record(struct BattleScript *owner, void *unused, struct SlotRecordCmd *cmd);
u32 cmd_slot_set_record_state(struct BattleScript *owner, struct BattleThread *thread,
                              struct SlotAnimStateCmd *cmd);
u32 cmd_slot_reload_object(struct BattleScript *owner, void *unused, struct SlotAnimReloadCmd *cmd);
u32 cmd_slot_set_cmd_state(struct BattleScript *owner, struct BattleThread *thread, struct SlotStateCmd *cmd);
u32 cmd_slot_reload_flagged(struct BattleScript *owner, void *unused, struct SlotReloadCmd *cmd);
u32 cmd_slot_mode_owner(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_slot_mode_cmd(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_slot_copy_tile(struct BattleScript *owner, struct BattleThread *thread, s32 *args);
u32 cmd_set_var_distance(struct BattleScript *owner, struct BattleThread *thread, struct DistanceVarCmd *cmd,
                         u32 *vars);
u32 cmd_set_var_from_source(struct BattleScript *owner, struct BattleThread *thread, struct SourceVarCmd *cmd,
                            u32 *vars);
u32 cmd_set_var_from_slot_field(struct BattleScript *owner, struct BattleThread *thread, s32 *cmd, u32 *vars);
u32 cmd_slot_set_field(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_link_list(void *unused0, void *unused1, u32 *cmd);
u32 slot_cmds_cmd_slot_set_motion(void *unused0, void *unused1, u32 *args);
u32 cmd_slot_spawn_a(struct BattleScript *owner, struct BattleThread *thread, u32 *cmd);
u32 cmd_slot_spawn_b(struct BattleScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_release(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_move_step(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_slot_set_bits(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_set_bit_pair(void *unused0, struct BattleThread *thread, u32 *cmd);
u32 cmd_world_slot(void *unused0, void *unused1, u32 *cmd);
u32 cmd_slot_table(void *unused0, void *unused1, u32 *cmd);
u32 slot_follow_source(struct BattleScript *owner, struct BattleThread *thread, u32 *cmd);
u32 cmd_set_ctx_fields(struct BattleScript *owner, void *unused, s32 *args);
u32 cmd_world_scroll(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_set_scroll(void *unused0, struct ScriptThread *thread, u32 *cmd);
u32 cmd_flags_show(void *unused0, void *unused1, u32 *cmd);
u32 list_slot_ops_cmd_world_mode(void *unused0, void *unused1, s32 *cmd);
u32 draw_list_item(struct BattleScript *owner, struct TextHolder *unused1, void *unused2, u32 *data);
u32 cmd_spawn_item(struct BattleScript *owner, void *unused, s32 *args);
void refresh_slot_view(void *unused0, s16 idx);
void slot_apply_anim(void *unused0, s16 idx);
void slot_reload_record(void *unused0, s16 idx, s32 recordArg);

#endif /* GUARD_SCRIPT_SLOT_CMDS_H */
