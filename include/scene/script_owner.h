#ifndef GUARD_SCENE_SCRIPT_OWNER_H
#define GUARD_SCENE_SCRIPT_OWNER_H

#include "global.h"

struct MenuScript;
struct ScriptThread;
struct TextLayer;
struct TileHeap;
struct TweenMoveCmd;
struct TweenPlaceCmd;

/* The menu scripts: a task of the menu screen with a main thread and one for each of the screen's 12 sprites
 * (struct TweenEntry), their own commands and the command switch. "Own" commands work on the sprite whose
 * thread runs, "slot" commands on the one they name. */

void menu_script_update(struct MenuScript *script);
void menu_script_speech_box_at(struct MenuScript *script, s32 x, s32 y, u32 text);
struct TileHeap *menu_script_init_text(struct MenuScript *script, u8 layer, u8 pal, u32 vramAddr,
                                       u32 textSize, void *gfx, u16 bgArg, u32 timerTile, u8 timerPalette,
                                       u8 keepTweens);
void menu_script_update_waits(struct MenuScript *script);
void menu_script_reset(struct MenuScript *script);
void menu_slot_save_sprite(struct MenuScript *script, u8 index);
void menu_slot_restore_sprite(struct MenuScript *script, u8 idx);
u8 menu_script_next_command(struct MenuScript *script, struct ScriptThread *thread);
s8 menu_script_run_command(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_start_slot_script(struct MenuScript *script, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_menu_own_set_shown(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_own_set_value(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_set_value(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_play_sprite_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_own_move(struct MenuScript *script, struct ScriptThread *thread, struct TweenMoveCmd *args);
u32 cmd_menu_own_set_position(struct MenuScript *script, void *unused, struct TweenPlaceCmd *args);
u32 cmd_menu_speech_box(struct MenuScript *script, struct TextLayer *unused1, void *unused2, u32 *args);
u32 cmd_menu_own_show_emote(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_wait_fade(struct MenuScript *script, struct ScriptThread *thread);
u32 cmd_menu_fade(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_wait_and_resume(struct MenuScript *script, struct ScriptThread *thread);
u32 cmd_menu_own_move_in_direction(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_show_cursor(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_return(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_wait_unpacking(struct MenuScript *script, struct ScriptThread *thread);
u32 cmd_menu_load_sprite(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_show_frame(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_show_anim(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_play_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_slot_show_sprite_anim(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_own_show_anim(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_own_play_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_own_show_sprite_anim(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_own_play_sprite_anim(struct MenuScript *script, struct ScriptThread *thread, u32 *args);
u32 cmd_menu_start_side_script(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_stop_slot_script(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_slot_set_shown(struct MenuScript *script, void *unused, u32 *args);
u32 cmd_menu_wait_slot_script(struct MenuScript *script, struct ScriptThread *thread, u32 *args, u8 caller);
u32 cmd_menu_pause_slot_script(struct MenuScript *script, void *unused, u32 *args);
u32 menu_script_run_thread(struct MenuScript *script, struct ScriptThread *thread);
void menu_script_free_sprites(struct MenuScript *script);
void menu_script_clear_threads(struct MenuScript *script);
void menu_script_count_anim(struct MenuScript *script, struct ScriptThread *thread, u8 index);
void menu_script_step_move(struct MenuScript *script, struct ScriptThread *thread, u8 slot);
u8 menu_script_mode(struct MenuScript *script);
void menu_script_stop(struct MenuScript *script);
void menu_script_freeze(struct MenuScript *script);
void menu_script_clear(struct MenuScript *script);
void menu_script_start(struct MenuScript *script, u32 pc);
void menu_script_close_text(struct MenuScript *script);
void menu_script_destroy(struct MenuScript *script, u32 arg);
struct MenuScript *menu_script_init(struct MenuScript *script, u32 prio, const u8 *tag);

#endif /* GUARD_SCENE_SCRIPT_OWNER_H */
