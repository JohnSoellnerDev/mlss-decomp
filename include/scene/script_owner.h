#ifndef GUARD_SCENE_SCRIPT_OWNER_H
#define GUARD_SCENE_SCRIPT_OWNER_H

#include "global.h"

struct MenuScript;
struct ScriptThread;
struct TextLayer;
struct TileHeap;

/* Script owner: its per-frame step, script records and record commands, and create/destroy. */

void menu_script_update(struct MenuScript *owner);
void menu_script_speech_box_at(struct MenuScript *owner, s32 x, s32 y, u32 arg);
struct TileHeap *menu_script_init_text(struct MenuScript *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize,
                                       void *gfx, u16 bgArg, u32 timerTile, u8 timerPalette, u8 keep_slots);
void menu_script_update_waits(struct MenuScript *owner);
void menu_script_reset(struct MenuScript *owner);
void menu_slot_save_sprite(struct MenuScript *owner, u8 index);
void menu_slot_restore_sprite(struct MenuScript *owner, u8 idx);
u8 menu_script_next_command(struct MenuScript *owner, struct ScriptThread *thread);
s8 menu_script_run_command(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_start_slot_script(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_menu_own_set_shown(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_own_set_value(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_slot_set_value(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_slot_play_sprite_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_own_move(struct MenuScript *owner, struct ScriptThread *thread, s32 *data);
u32 cmd_menu_own_set_position(struct MenuScript *owner, void *unused, u32 *data);
u32 cmd_menu_speech_box(struct MenuScript *owner, struct TextLayer *unused1, void *unused2, u32 *args);
u32 cmd_menu_own_show_emote(struct MenuScript *owner, void *unused, u32 *data);
u32 cmd_menu_wait_fade(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_menu_fade(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_wait_and_resume(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_menu_own_move_in_direction(struct MenuScript *owner, struct ScriptThread *thread, u32 *data);
u32 cmd_menu_show_cursor(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_return(struct MenuScript *owner, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_wait_unpacking(struct MenuScript *owner, struct ScriptThread *thread);
u32 cmd_menu_load_sprite(struct MenuScript *owner, void *unused, u32 *args);
u32 cmd_menu_slot_show_frame(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_slot_show_anim(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_slot_play_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_menu_slot_show_sprite_anim(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_own_show_anim(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_own_play_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_menu_own_show_sprite_anim(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_own_play_sprite_anim(struct MenuScript *owner, struct ScriptThread *thread, u32 *cmd);
u32 cmd_menu_start_side_script(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_stop_slot_script(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_slot_set_shown(struct MenuScript *owner, void *unused, u32 *cmd);
u32 cmd_menu_wait_slot_script(struct MenuScript *owner, struct ScriptThread *thread, u32 *args, u8 key);
u32 cmd_menu_pause_slot_script(struct MenuScript *owner, void *unused, u32 *cmd);
u32 menu_script_run_thread(struct MenuScript *owner, struct ScriptThread *thread);
void menu_script_free_sprites(struct MenuScript *owner);
void menu_script_clear_threads(struct MenuScript *owner);
void menu_script_count_anim(struct MenuScript *owner, struct ScriptThread *thread, u8 index);
void menu_script_step_move(struct MenuScript *owner, struct ScriptThread *thread, u8 slot);
u8 menu_script_mode(struct MenuScript *owner);
void menu_script_stop(struct MenuScript *owner);
void menu_script_freeze(struct MenuScript *owner);
void menu_script_clear(struct MenuScript *owner);
void menu_script_start(struct MenuScript *owner, u32 pc);
void menu_script_close_text(struct MenuScript *owner);
void menu_script_destroy(struct MenuScript *owner, u32 arg);
struct MenuScript *menu_script_init(struct MenuScript *owner, u32 prio, const u8 *tag);

#endif /* GUARD_SCENE_SCRIPT_OWNER_H */
