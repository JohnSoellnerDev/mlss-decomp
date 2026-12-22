#ifndef GUARD_SCRIPT_ENTITY_CMDS_H
#define GUARD_SCRIPT_ENTITY_CMDS_H

#include "global.h"

struct FieldObj;
struct ListObjArgs;
struct MoveToSlotArgs;
struct MoveTowardArgs;
struct ObjStateArgs;
struct ScriptTask;
struct ScriptThread;
struct Track;

/* Script commands that set entity boxes, modes, fields, camera tracks and motion slots. */

s8 cmd_start_thread(struct ScriptTask *owner, struct ScriptThread *unused, u32 *args);
s8 cmd_stop_thread(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args);
s8 cmd_set_object_flag(struct ScriptTask *owner, struct FieldObj *obj, void *unused, s32 *args);
s8 cmd_set_object_value(struct ScriptTask *owner, struct FieldObj *obj, void *unused, u32 *args);
s8 cmd_entry_set_flag(struct ScriptTask *owner, void *unused, u32 *args);
s8 cmd_entry_set_value(struct ScriptTask *owner, void *unused, u32 *args);
s8 cmd_set_camera_target(struct ScriptTask *owner, void *unused1, u32 *args);
s8 cmd_entry_show_frame(struct ScriptTask *owner, void *unused, u32 *args);
u32 cmd_play_sprite_anim_then_idle(struct ScriptTask *owner, struct FieldObj *obj,
                                   struct ScriptThread *thread, struct ObjStateArgs *args);
u32 cmd_entry_play_sprite_anim_then_idle(struct ScriptTask *owner, void *unused1, struct ListObjArgs *args);
s8 cmd_set_party_sprite(struct ScriptTask *owner, void *unused, u32 *args);
s8 cmd_allow_keys(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 *args);
s8 cmd_branch_if_entry(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args);
s8 cmd_swing_to_point(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                      struct MoveTowardArgs *args);
s8 cmd_swing_to_entry(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                      struct MoveToSlotArgs *args);
s8 cmd_turn_object(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_set_wander_area(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
s8 cmd_set_path_point(void *unused0, struct FieldObj *entity, void *unused2, struct Track *track);
s8 cmd_set_orbit_sectors(struct ScriptTask *owner, struct FieldObj *entity, struct ScriptThread *thread,
                         u32 *cmds);
s8 cmd_set_behaviour_value(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
s8 cmd_set_behaviour_values(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
s8 cmd_set_behaviour(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
s8 cmd_set_behaviour_and_sensor(void *unused0, struct FieldObj *entity, void *unused2, u32 *args);
s8 cmd_scroll_to_entry(struct ScriptTask *owner, struct ScriptThread *thread, struct Track *track);
s8 cmd_start_motion(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmd);
s8 cmd_start_shake(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_ENTITY_CMDS_H */
