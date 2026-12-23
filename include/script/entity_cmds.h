#ifndef GUARD_SCRIPT_ENTITY_CMDS_H
#define GUARD_SCRIPT_ENTITY_CMDS_H

#include "global.h"

struct FieldObj;
struct EntryPlaySpriteCmd;
struct SwingToEntryCmd;
struct SwingToPointCmd;
struct ObjPlaySpriteCmd;
struct ScriptTask;
struct ScriptThread;
struct PathPointCmd;
struct ScrollToEntryCmd;

/* Commands of the field scripts, first part: threads, flags and values of objects, the camera, moves on a
 * circle and what the enemies do on their own. Those without "entry" in their name work on the object whose
 * script runs, the others on the one they name. */

s8 cmd_start_thread(struct ScriptTask *script, struct ScriptThread *unused, u32 *args);
s8 cmd_stop_thread(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_set_object_flag(struct ScriptTask *script, struct FieldObj *obj, void *unused, s32 *args);
s8 cmd_set_object_value(struct ScriptTask *script, struct FieldObj *obj, void *unused, u32 *args);
s8 cmd_entry_set_flag(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_entry_set_value(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_camera_target(struct ScriptTask *script, void *unused1, u32 *args);
s8 cmd_entry_show_frame(struct ScriptTask *script, void *unused, u32 *args);
u32 cmd_play_sprite_anim_then_idle(struct ScriptTask *script, struct FieldObj *obj,
                                   struct ScriptThread *thread, struct ObjPlaySpriteCmd *args);
u32 cmd_entry_play_sprite_anim_then_idle(struct ScriptTask *script, void *unused1,
                                         struct EntryPlaySpriteCmd *args);
s8 cmd_set_party_sprite(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_allow_keys(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_branch_if_entry(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_swing_to_point(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                      struct SwingToPointCmd *args);
s8 cmd_swing_to_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                      struct SwingToEntryCmd *args);
s8 cmd_turn_object(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_set_wander_area(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds);
s8 cmd_set_path_point(void *unused0, struct FieldObj *obj, void *unused2, struct PathPointCmd *args);
s8 cmd_set_orbit_sectors(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         u32 *cmds);
s8 cmd_set_behaviour_value(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds);
s8 cmd_set_behaviour_values(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmds);
s8 cmd_set_behaviour(void *unused0, struct FieldObj *obj, void *unused2, u32 *args);
s8 cmd_set_behaviour_and_sensor(void *unused0, struct FieldObj *obj, void *unused2, u32 *args);
s8 cmd_scroll_to_entry(struct ScriptTask *script, struct ScriptThread *thread, struct ScrollToEntryCmd *args);
s8 cmd_start_motion(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmd);
s8 cmd_start_shake(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_ENTITY_CMDS_H */
