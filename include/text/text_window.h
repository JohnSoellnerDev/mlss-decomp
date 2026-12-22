#ifndef GUARD_TEXT_TEXT_WINDOW_H
#define GUARD_TEXT_TEXT_WINDOW_H

#include "global.h"
#include "struct/text_printer.h"

struct BinaryOpArgs;
struct CmpMatchRecord;
struct CmpRecord;
struct CounterRec;
struct FieldObj;
struct GameVars;
struct KeyGroupRecord;
struct KeyMatchRecord;
struct ScriptTask;
struct ScriptThread;
struct Emotes;
struct Sprite;
struct TextLayer;
struct TextItemRec;
struct TextBox;
struct TileHeap;
struct VarCmd;

/* The parts of the text boxes, the heap for their tiles, the emotes, and the variables of the scripts */

void text_box_draw_speech_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_draw_shout_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_draw_plaque_frame(struct TextLayer *layer, u32 target, s16 x, s16 y, u8 w, u8 h);
void text_box_set_pointer(struct TextLayer *unused0, struct TextBox *rec, u32 unused2, u32 unused3, u8 row,
                          u16 x, u16 flags);
void text_box_new_page(struct TextLayer *layer, struct TextBox *slot);
void *emotes_init(struct Emotes *table);
u8 emote_show(struct Emotes *table, u8 objIndex, u8 record, u8 follow, s16 x, s16 y, u8 lifetime);
u32 text_measure_pages(struct TextPrinter printer, u32 mode);
void text_insert_command(struct TextPrinter *printer, u32 advance);
void *format_decimal(void *dst, u16 width, s32 value);
char *copy_item_name(char *dst, u16 idx);
void text_insert_free(void);
void text_insert_alloc(void);
void text_system_close(void);
void text_system_open(void);
void emote_place(struct Emotes *table, u8 idx);
u8 emote_countdown(struct Emotes *table, u8 idx);
void emote_hide(struct Emotes *table, u8 idx);
void emotes_destroy(struct Emotes *emotes, u32 flags);
u32 text_tile_number(struct TextLayer *layer, u32 addr);
void text_sound_update(struct TextLayer *unused, u32 sound, u32 mode);
void text_box_map_tiles(struct TextLayer *layer, struct TextBox *slot, u16 x, u16 y, u8 width, u8 height);
void text_box_mark_dirty(struct TextLayer *unused, struct TextBox *slot, s16 left, s16 top, s16 right,
                         s16 bottom);
void text_box_fill_blue(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_white_2(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_white(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_clear(struct TextLayer *unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void text_box_fill_buffer(struct TextLayer *unused0, u32 tiles, u32 unused2, u32 unused3, u8 cols, u8 rows,
                          u32 pattern);
struct TileHeap *text_layer_heap(struct TextLayer *layer);
u32 text_box_text_size(struct TextLayer *layer, void *data, u32 mode);
u32 lang_text_size(struct TextLayer *unused, u8 **table);
void text_box_unpause(struct TextLayer *layer, u16 k);
void tile_heap_free(struct TileHeap *st, u32 blockStart);
u32 tile_heap_alloc(struct TileHeap *st, u32 wanted);
void tile_heap_destroy(struct TileHeap *heap, u32 flags);
struct TileHeap *tile_heap_init(struct TileHeap *state, u32 start, u32 size, u32 count);
u16 vector_angle(s32 x, s32 y);
void bros_attack_enable(s16 slot, s16 field, u16 bitIndex);
void bros_attack_disable(s16 slot, s16 field, u16 bitIndex);
u32 script_fetch_command(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                         u32 *localFlags, u32 *threadFlags);
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag);
/* A flag of the game */
#define GAME_FLAG(flag) test_flag(gGameVars->roomFlags, NULL, flag)
void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value);
u16 read_var(u16 id);
void write_var(u16 id, u16 value);
void script_reader_free(void);
void script_reader_alloc(void);
u32 var_count_down(u16 id);
u16 var_count_up(u16 id);
void set_script_var(u32 *vars, u32 *threadVars, s16 index, u32 value);
u32 get_script_var(u32 *vars, u32 *threadVars, s16 index);
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value);
u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id);
void game_vars_free(void);
void game_vars_alloc(void);
u32 cmd_text_box(void *ctx, struct TextLayer *obj, void *unused, s32 *args);
u32 cmd_screen_timer(void *unused0, void *unused1, s32 *args);
u32 cmd_change_bro_stats(void *unused0, void *unused1, s32 *args);
u32 cmd_set_bros_attack(void *ctx, void *unused, u32 *args);
u32 cmd_change_goods(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars);
u32 cmd_set_var_goods(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_loop_next(void *ctx, struct ScriptThread *thread, struct CounterRec *rec);
void thread_set_queued(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_set_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_clear_queued(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller);
void thread_queue_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void thread_start_script(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
u8 thread_wait_for_anim(void *ctx, struct ScriptThread *thread, struct Sprite *sub, u8 wait, u8 flip);
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y);
void script_direction_offset(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
void thread_count_wait(void *ctx, struct ScriptThread *thread);
u8 script_compare(void *ctx, u32 op, u32 a, u32 b);
u32 cmd_set_var_language(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_rumble(void *ctx, void *unused, u32 *rec);
u32 cmd_system(void *ctx, void *unused, u32 *mode_ptr);
u32 cmd_case(void *ctx, struct ScriptThread *thread, struct CmpRecord *rec);
u32 cmd_loop_leave(void *ctx, struct ScriptThread *thread);
u32 cmd_switch(void *ctx, struct ScriptThread *thread, u32 *value);
u32 cmd_loop_start(void *ctx, struct ScriptThread *thread, u32 *src);
u32 cmd_branch_random(void *ctx, struct ScriptThread *thread, u32 *table);
u32 cmd_set_var_random(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_set_key_sounds(void *ctx, void *unused, u16 *rec);
u32 cmd_branch_if_keys_fired(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec);
u32 cmd_branch_if_keys(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec);
u32 cmd_set_var_keys_fired(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 cmd_set_var_keys(void *ctx, struct ScriptThread *thread, struct KeyGroupRecord *src, u32 *vars);
u32 cmd_menu_allow_keys(void *ctx, void *unused, u32 *src);
u32 cmd_turn_dpad(void *ctx, void *unused, u8 *mode);
u32 cmd_press_keys(void *ctx, void *unused, u32 *src);
u32 cmd_branch_if(void *ctx, struct ScriptThread *thread, struct CmpMatchRecord *rec);
u32 cmd_set_var(void *ctx, struct ScriptThread *thread, struct BinaryOpArgs *args, u32 *vars, u32 *localFlags,
                u32 *threadFlags);
u32 cmd_set_var_bro_stat(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_set_var_timer(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 cmd_set_timer_pos(void *ctx, void *unused, u32 *args);
u32 cmd_set_timer_direction(void *ctx, void *unused, u32 *args);
u32 cmd_set_timer_time(void *ctx, void *unused, u32 *args);
u32 cmd_none(void);
u32 cmd_wait_emote(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id);
u32 cmd_none_2(void);
u32 cmd_hide_emote(void *ctx, struct Emotes *table, void *unused, u32 *id);
u32 cmd_set_var_choice(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars);
u32 cmd_branch_if_choice(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_branch_if_text_open(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_set_sound_volume(void *ctx, void *unused, u32 *rec);
u32 cmd_sound(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_music_with_volume(void *ctx, void *unused, u32 *args);
u32 cmd_music(void *ctx, struct ScriptThread *thread, u32 *args);
u32 cmd_set_cancel_choice(void *ctx, void *unused, u32 *arg);
u32 cmd_text_pause(void *unused, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_close_text(void *ctx, struct TextLayer *text, void *unused, u32 *slotArg);
u32 cmd_wait_text(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 cmd_text_box_at(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec);
u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec);
u32 cmd_wait(void *ctx, struct ScriptThread *thread, u32 *count);
u32 cmd_branch_or_call(void *ctx, struct ScriptThread *thread, u32 *record);
u32 cmd_return(void *ctx, struct ScriptThread *thread);
/* Node command handlers run by battle_script_run_command */
u32 cmd_end(void *ctx, struct ScriptThread *thread);
void field_script_update_objects(struct ScriptTask *owner);
void field_script_count_anim(void *ctx, struct FieldObj *obj, struct ScriptThread *thread);
void field_script_start_on_free(struct ScriptTask *owner, struct FieldObj *obj, u8 mode, u32 pc);
u8 field_script_next_command(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread);
u32 field_script_run_command(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                             u32 *args);
s8 cmd_start_object_script(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *rec,
                           u32 *args, u8 cur);

#endif /* GUARD_TEXT_TEXT_WINDOW_H */
