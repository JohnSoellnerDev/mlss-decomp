#ifndef GUARD_SCRIPT_FIELD_ROOM_CMDS_H
#define GUARD_SCRIPT_FIELD_ROOM_CMDS_H

#include "global.h"

struct ChangeRoomArgs;
struct FieldObj;
struct PlaceArgs;
struct ScriptTask;
struct ScriptThread;
struct VarDirCmd;

void script_wait_for_move(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                          u32 unused);

s8 cmd_branch_if_condition(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                           u32 *args);
s8 cmd_stop_watch(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_set_watch_object(struct ScriptTask *script, void *unused, s32 *args);
s8 cmd_set_var_contact_keys(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_set_var_map_cell(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_set_var_direction(struct ScriptTask *script, struct ScriptThread *thread, struct VarDirCmd *cmd,
                         u32 *vars);

s8 cmd_revive_enemies(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_wait_bros_action(struct ScriptTask *script, struct ScriptThread *thread);
s8 cmd_wait_room_transition(struct ScriptTask *script, struct ScriptThread *thread);
s8 cmd_room_display(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_pair_move(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_control_pair(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_control_spin(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_wait_bros_together(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);

s8 cmd_allow_switch(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_branch_if_inventory_empty(void *unused0, struct ScriptThread *thread, u32 *args);
s8 cmd_end_game(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_open_menu(struct ScriptTask *script, void *unused, s32 *args);
s8 cmd_control_fade(struct ScriptTask *script, void *unused, s32 *args);
s8 cmd_wait_fade(struct ScriptTask *script, struct ScriptThread *thread);
s8 cmd_fade_palettes_to_colour(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_fade_palettes(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_fade_screen(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_camera_centered(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_map_change_flag(void *unused0, void *unused1, s32 *args);

s8 cmd_wait_shake(void *unused, struct ScriptThread *thread, u32 *args);
s8 cmd_stop_shake(void *unused0, void *unused1, u32 *args);
s8 cmd_stop_map_palette_anim(struct ScriptTask *script, void *unused, u8 *args);
s8 cmd_start_map_palette_anim(struct ScriptTask *script, void *unused, u8 *args);
s8 cmd_start_map_animation(struct ScriptTask *script, void *unused, u16 *args);
s8 cmd_change_map(struct ScriptTask *script, void *unused, u16 *args);

s8 cmd_wait_motion(void *unused, struct FieldObj *obj, struct ScriptThread *thread);
s8 cmd_scroll_to_leader(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_set_layer_speeds(struct ScriptTask *script, void *unused, s32 *args);
s8 cmd_scroll_camera(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_change_room(struct ScriptTask *owner, void *unused, struct ChangeRoomArgs *args);
s8 cmd_change_room_cells(struct ScriptTask *owner, void *unused, struct ChangeRoomArgs *args);

s8 cmd_set_move_points(void *unused0, struct FieldObj *obj, void *unused2, u32 *args);
s8 cmd_set_wander_lengths(void *unused0, struct FieldObj *obj, void *unused2, u32 *args);
s8 cmd_control_tweens(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                      s32 *args);
s8 cmd_tween_rotation(void *unused0, struct FieldObj *obj, void *unused2, s32 *args);
s8 cmd_tween_scale(void *unused0, struct FieldObj *obj, void *unused2, s32 *args);

s8 cmd_branch_if_entry_jumping(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_branch_if_jumping(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_jump(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
s8 cmd_move_beside_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *args);
s8 cmd_place_at_entry(struct ScriptTask *script, struct FieldObj *obj, void *unused2, s32 *args);
s8 cmd_place_at_point(struct ScriptTask *script, struct FieldObj *obj, void *unused2, struct PlaceArgs *args);
s8 cmd_move_to_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
s8 cmd_move_in_direction(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *args);
s8 cmd_move_object(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args);

#endif /* GUARD_SCRIPT_FIELD_ROOM_CMDS_H */
