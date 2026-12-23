#ifndef GUARD_SCRIPT_FIELD_EVENT_CMDS_H
#define GUARD_SCRIPT_FIELD_EVENT_CMDS_H

#include "global.h"

struct FieldObj;
struct ObjectPropCmd;
struct ScriptTask;
struct ScriptThread;

s8 cmd_show_speech_box(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_show_emote(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_bros_formation(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_branch_if_bros(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_set_enemy_defeated(void *unused0, void *unused1, u32 *args);
s8 cmd_set_object_or_room_flag(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_var_room_value(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_set_var_object_property(struct ScriptTask *script, struct ScriptThread *thread,
                               struct ObjectPropCmd *cmd, u32 *vars);
s8 cmd_set_watch_rect(void *unused0, void *unused1, u32 *args);
s8 cmd_set_watch_box(void *unused0, void *unused1, u32 *args);
s8 cmd_start_watch(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);

#endif /* GUARD_SCRIPT_FIELD_EVENT_CMDS_H */
