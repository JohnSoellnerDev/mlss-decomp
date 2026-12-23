#ifndef GUARD_EFFECT_EFFECT_STATE_H
#define GUARD_EFFECT_EFFECT_STATE_H

#include "global.h"

struct ObjectPropCmd;
struct FieldObj;
struct FieldScript;
struct ChangeRoomArgs;
struct ScriptTask;
struct ScriptThread;
struct VarDirCmd;

/* The tasks that run the field's scripts, and the commands only these scripts have. */

s8 cmd_show_speech_box(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_show_emote(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_bros_formation(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_branch_if_bros(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_set_record_done(void *unused0, void *unused1, u32 *args);
s8 cmd_set_object_or_room_flag(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_var_room_value(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars);
s8 cmd_set_var_object_property(struct ScriptTask *script, struct ScriptThread *thread,
                               struct ObjectPropCmd *cmd, u32 *vars);
s8 cmd_set_watch_rect(void *unused0, void *unused1, u32 *args);
s8 cmd_set_watch_box(void *unused0, void *unused1, u32 *args);
s8 cmd_start_watch(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread, u32 *args);
void side_script_update(struct FieldScript *script);
struct FieldScript *field_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag);
void field_script_update(struct FieldScript *script);
void field_script_show_window(u32 unused, u16 y, u8 *text, u16 width);
void field_script_update_sprites(struct FieldScript *script);
void field_script_start_room(struct FieldScript *script, u32 pc);
void field_script_start_object_event(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg,
                                     u8 stageMask, u16 scriptId);
void field_script_init_text(struct FieldScript *script, u16 screenOfs, u16 charOfs);
void field_script_reset(struct FieldScript *script);
void field_script_update_waits(struct FieldScript *script);
void field_script_step_shake(struct FieldScript *script);
void field_script_step_motions(struct FieldScript *script);
void field_script_free_text(struct FieldScript *script);
void field_script_init_sprites(struct FieldScript *script, u16 timerTile, u8 timerPalette);
void field_script_restart_object(struct FieldScript *script, u8 idx, u32 pc);
void field_script_start_event(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId);
void field_script_clear_text_box(struct FieldScript *script);
void field_script_destroy(struct FieldScript *script, u32 flags);
void side_script_update_waits(struct FieldScript *script);
void side_script_destroy(struct FieldScript *script, u32 flags);
struct FieldScript *side_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag);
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
s8 cmd_update_enemies(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_wait_bros_action(struct ScriptTask *script, struct ScriptThread *thread);
s8 cmd_wait_room_transition(struct ScriptTask *script, struct ScriptThread *thread);
s8 cmd_room_display(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_set_pair_move(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_control_pair(struct ScriptTask *script, void *unused, u32 *args);
s8 cmd_pair_land_on_entry(struct ScriptTask *script, struct ScriptThread *thread, s32 *args);
s8 cmd_wait_bros_together(struct ScriptTask *script, struct ScriptThread *thread, u32 *args);
s8 cmd_allow_switch(struct ScriptTask *script, void *unused, u32 *flag);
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
s8 cmd_place_at_point(struct ScriptTask *script, struct FieldObj *obj, void *unused2, s32 *block);
s8 cmd_move_to_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args);
s8 cmd_move_in_direction(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *args);
s8 cmd_move_object(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args);

#endif /* GUARD_EFFECT_EFFECT_STATE_H */
