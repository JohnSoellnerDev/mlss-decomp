#ifndef GUARD_SCRIPT_OBJECT_CMDS_H
#define GUARD_SCRIPT_OBJECT_CMDS_H

#include "global.h"

struct Emotes;
struct FieldObj;
struct EntryChangeSpriteCmd;
struct ScriptTask;
struct Task;

/* Commands of the field scripts, second part: animations of the objects, their scripts and threads. After
 * them come the steps the scripts take each frame, and the emotes of the battle. */

s8 cmd_entry_control_sprite(struct ScriptTask *script, void *unused, u32 *block);
s8 cmd_entry_load_sprite(struct ScriptTask *script, void *unused, u32 *block);
s8 cmd_control_sprite(void *unused0, struct FieldObj *obj, void *unused2, s32 *args);
s8 cmd_load_sprite(void *unused0, struct FieldObj *obj, void *unused2, u16 *args);
u32 cmd_entry_play_anim_then_idle(struct ScriptTask *script, void *unused, u32 *args);
u32 cmd_play_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            s32 *block);
s8 cmd_entry_show_anim(struct ScriptTask *script, void *unused, u32 *args);
u32 cmd_entry_play_anim(struct ScriptTask *script, void *unused, u32 *block);
s8 cmd_entry_show_sprite_anim(struct ScriptTask *script, void *unused, s32 *args);
u32 cmd_entry_play_sprite_anim(struct ScriptTask *script, void *unused, struct EntryChangeSpriteCmd *args);
s8 cmd_entry_set_state(struct ScriptTask *script, void *unused, u32 *block);
s8 cmd_entry_restore_sprite(struct ScriptTask *script, void *unused, u32 *cmd);
s8 cmd_set_leader(struct ScriptTask *script, void *unused, u32 *block);
s8 cmd_show_anim(void *unused0, struct FieldObj *obj, void *unused2, u32 *block);
u32 cmd_play_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_show_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args);
u32 cmd_play_sprite_anim(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *args);
s8 cmd_use_up_block(void *unused0, struct FieldObj *obj, void *unused2, u32 *kind);
s8 cmd_flip_object(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args);
s8 cmd_set_palette_slot(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args);
s8 cmd_set_move_stops(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                      u32 *block);
s8 cmd_branch(void *unused, struct ScriptThread *thread, u32 *src);
s8 cmd_branch_if_last_script(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_set_var_thread_runs(void *unused0, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_branch_if_thread_runs(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_allow_second_event(void *unused0, void *unused1, u32 *args);
s8 cmd_stop_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *cmd);
s8 cmd_wait_object_script(struct ScriptTask *script, struct FieldObj *objRef, struct ScriptThread *thread,
                          u32 *rec, u32 callerArg, u32 countArg);
s8 cmd_pause_object_script(struct ScriptTask *script, struct ScriptThread *unused, u32 *cmd);
u32 obj_move_is_free(void *unused, struct FieldObj *obj);
void thread_start_queued(struct ScriptTask *script, struct ScriptThread *thread);
void field_script_check_jump(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
void field_script_check_move(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
void field_script_check_scroll(struct ScriptTask *script, void *unused, struct ScriptThread *thread);
u32 field_script_run_thread(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread);
void script_task_destroy(struct Task *task, u32 flags);
struct Task *script_task_init(struct Task *obj, u8 kind, const u8 *tag);
struct Emotes *battle_emotes_init(struct Emotes *table);
u8 battle_emote_show(struct Emotes *table, u8 objIndex, u8 record, u8 follow, s16 baseX, s16 baseY,
                     u8 lifetime);

#endif /* GUARD_SCRIPT_OBJECT_CMDS_H */
