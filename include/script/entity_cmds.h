#ifndef GUARD_SCRIPT_ENTITY_CMDS_H
#define GUARD_SCRIPT_ENTITY_CMDS_H

#include "global.h"

struct FieldObj;
struct ListObjArgs;
struct MoveToSlotArgs;
struct MoveTowardArgs;
struct ObjStateArgs;
struct ScriptTask;
struct Record;
struct ScriptThread;
struct Track;

/* Script commands that set entity boxes, modes, fields, camera tracks and motion slots. */

u32 register_effect_slot(struct ScriptTask *owner, struct ScriptThread *unused, u32 *args);
u32 reset_state_slot_kind(struct ScriptTask *owner, struct ScriptThread *thread, s32 *args);
u32 apply_object_command(struct ScriptTask *owner, struct FieldObj *obj, void *unused, s32 *args);
u32 dispatch_object_command(struct ScriptTask *owner, struct FieldObj *obj, void *unused, u32 *args);
u32 command_on_list_entry(struct ScriptTask *owner, void *unused, u32 *args);
u32 set_obj_flags_cmd(struct ScriptTask *owner, void *unused, u32 *args);
u32 set_host_flags(struct ScriptTask *owner, void *unused1, u32 *args);
u32 reset_host_entry(struct ScriptTask *owner, void *unused, u32 *args);
u32 set_obj_via_ptr(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                    struct ObjStateArgs *args);
u32 set_list_obj_state(struct ScriptTask *owner, void *unused1, struct ListObjArgs *args);
u32 set_record_from_args(struct ScriptTask *owner, void *unused, u32 *args);
u32 set_effect_key(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread, u32 *args);
u32 cmd_test_and_store(struct ScriptTask *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_move_toward(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                    struct MoveTowardArgs *args);
u32 cmd_move_slot(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                  struct MoveToSlotArgs *args);
u32 apply_stage_command(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread,
                        u32 *args);
u32 set_entity_box(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
u32 step_entity_track(void *unused0, struct FieldObj *entity, void *unused2, struct Track *track);
u32 set_quad_coords(struct ScriptTask *owner, struct FieldObj *entity, struct ScriptThread *thread,
                    u32 *cmds);
u32 set_entity_field(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
u32 set_box_fields(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
u32 set_entity_mode(void *unused0, struct FieldObj *entity, void *unused2, u32 *cmds);
u32 set_entity_mode_and_link(void *unused0, struct FieldObj *entity, void *unused2, u32 *args);
u32 start_track_move(struct ScriptTask *owner, struct ScriptThread *thread, struct Track *track);
u32 set_motion_slot(void *unused0, struct FieldObj *obj, void *unused2, u32 *cmd);
u32 set_effect_flags(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_ENTITY_CMDS_H */
