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
u32 set_obj_flag(void *ctx, void *unused, u32 *args);
u32 cmd_update_and_store(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars);
u32 cmd_read_store(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 counter_step_and_branch(void *ctx, struct ScriptThread *thread, struct CounterRec *rec);
void set_obj_params_a(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void set_obj_params_b(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void clear_obj_fields(void *ctx, struct ScriptThread *thread, struct ScriptThread *caller);
void reset_obj_params_a(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
void reset_obj_params_b(void *ctx, struct ScriptThread *thread, u32 pc, u32 end, u16 flags, u8 caller);
u8 flags_vars_set_obj_state(void *ctx, struct ScriptThread *thread, struct Sprite *sub, u8 wait, u8 flip);
u8 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y);
void unpack_stream_values(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
void tick_obj_timer(void *ctx, struct ScriptThread *thread);
u8 compare_op(void *ctx, u32 op, u32 a, u32 b);
u32 cmd_set_var_lang(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 request_if_idle(void *ctx, void *unused, u32 *rec);
u32 dispatch_obj_mode_call(void *ctx, void *unused, u32 *mode_ptr);
u32 set_obj_if_cmp(void *ctx, struct ScriptThread *thread, struct CmpRecord *rec);
u32 pop_obj_entry(void *ctx, struct ScriptThread *thread);
u32 set_obj_word_98(void *ctx, struct ScriptThread *thread, u32 *value);
u32 push_obj_entry(void *ctx, struct ScriptThread *thread, u32 *src);
u32 pick_random_entry(void *ctx, struct ScriptThread *thread, u32 *table);
u32 random_obj_placement(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 call_b0c0(void *ctx, void *unused, u16 *rec);
u32 copy_on_key_match_a(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec);
u32 copy_on_key_match_b(void *ctx, struct ScriptThread *thread, struct KeyMatchRecord *rec);
u32 set_var_from_keys(void *ctx, struct ScriptThread *thread, struct VarCmd *cmd, u32 *vars);
u32 set_var_from_key_group(void *ctx, struct ScriptThread *thread, struct KeyGroupRecord *src, u32 *vars);
u32 set_key_ignore_mask(void *ctx, void *unused, u32 *src);
u32 set_key_mode_bits(void *ctx, void *unused, u8 *mode);
u32 set_shadow_bits(void *ctx, void *unused, u32 *src);
u32 copy_if_cmp_match(void *ctx, struct ScriptThread *thread, struct CmpMatchRecord *rec);
u32 binary_op_and_set_var(void *ctx, struct ScriptThread *thread, struct BinaryOpArgs *args, u32 *vars,
                          u32 *localFlags, u32 *threadFlags);
u32 cmd_store_obj_field(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 store_obj_byte_to_var(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 set_cur_obj_26_27(void *ctx, void *unused, u32 *args);
u32 set_cur_obj_29(void *ctx, void *unused, u32 *args);
u32 cur_obj_bbf8(void *ctx, void *unused, u32 *args);
u32 stub_return_1_080EB624(void);
u32 branch_if_list_entry(void *ctx, struct Emotes *table, struct ScriptThread *thread, u32 *id);
u32 stub_return_1_b(void);
u32 clear_list_entry(void *ctx, struct Emotes *table, void *unused, u32 *id);
u32 set_var_from_text_byte(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars);
u32 store_if_text_byte(void *ctx, struct ScriptThread *thread, u32 *args);
u32 copy_if_slot_bit(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 set_ramp0_if_zero(void *ctx, void *unused, u32 *rec);
u32 slot_value_cmd(void *ctx, struct ScriptThread *thread, u32 *args);
u32 set_slot_param(void *ctx, void *unused, u32 *args);
u32 slot_target_cmd(void *ctx, struct ScriptThread *thread, u32 *args);
u32 set_text_window_32(void *ctx, void *unused, u32 *arg);
u32 bump_or_branch_record(void *unused, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 map_rects_cmd(void *ctx, struct TextLayer *text, void *unused, u32 *slotArg);
u32 branch_if_state_bit(void *ctx, struct TextLayer *text, struct ScriptThread *thread, u32 *args);
u32 draw_text_item_raw(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec);
u32 text_item_draw_stored_flags(void *ctx, struct TextLayer *text, void *unused, struct TextItemRec *rec);
u32 set_obj_word9c_flag(void *ctx, struct ScriptThread *thread, u32 *count);
u32 set_obj_word0_saved(void *ctx, struct ScriptThread *thread, u32 *record);
u32 restore_obj_word0(void *ctx, struct ScriptThread *thread);
/* Node command handlers run by run_node_command */
u32 reset_cursor(void *ctx, struct ScriptThread *thread);
void update_owner_objects(struct ScriptTask *owner);
void update_obj_sub_state(void *ctx, struct FieldObj *obj, struct ScriptThread *thread);
void set_obj_mode(struct ScriptTask *owner, struct FieldObj *obj, u8 mode, u32 pc);
u8 field_script_next_command(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread);
u32 field_script_run_command(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                             u32 *args);
s8 cmd_start_object_script(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *rec,
                           u32 *args, u8 cur);

#endif /* GUARD_TEXT_TEXT_WINDOW_H */
