#ifndef GUARD_TEXT_TEXT_WINDOW_H
#define GUARD_TEXT_TEXT_WINDOW_H

#include "global.h"
#include "struct/text_printer.h"

struct FieldObj;
struct ScriptTask;
struct Sprite;
struct BinaryOpArgs;
struct CmpMatchRecord;
struct CmpRecord;
struct CounterRec;
struct FreeListState;
struct GameVars;
struct KeyGroupRecord;
struct KeyMatchRecord;
struct ScriptThread;
struct SlotTable;
struct TextSlot;
struct TextHolder;
struct TextItemRec;
struct TextPair;
struct TextStream;
struct VarCmd;

/* Text window with its slot tile uploads, text layout, and the heap for text records. */

void draw_obj_dma_tiles(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h);
void upload_box_frame(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h);
void dma_tile_upload(struct TextHolder *holder, u32 target, s16 x, s16 y, u8 w, u8 h);
void set_obj_fields(u32 unused0, struct TextSlot *rec, u32 unused2, u32 unused3, u8 row, u16 x, u16 flags);
void slot_tile_upload_draw_obj_tiles(struct TextHolder *holder, struct TextSlot *slot);
void *init_slot_table(struct SlotTable *table);
/* Old-style definition: callers pass the arguments as full words. */
u8 claim_table_slot(struct SlotTable *table, s32 objIndex, s32 record, s32 follow, s32 x, s32 y,
                    s32 lifetime);
u32 layout_text_run(struct TextPrinter printer, u32 mode);
void text_stream_step(struct TextStream *st, u32 advance);
void *format_decimal(void *dst, u16 width, s32 value);
char *text_copy_entry(char *dst, u16 idx);
void text_state_free(void);
void text_state_alloc(void);
void text_window_close(void);
void text_window_open(void);
void update_slot_bounds(struct SlotTable *table, u8 idx);
u32 slot_countdown(struct SlotTable *table, u32 idx);
void slot_obj_clear(struct SlotTable *table, u8 idx);
void free_ptr_pair(void **slot, u32 flags);
u32 slot_column(struct TextHolder *holder, u32 addr);
void text_mode_update(u32 unused, u32 sound, u32 mode);
void fill_tile_map_rect(struct TextHolder *holder, struct TextSlot *slot, u16 x, u16 y, u8 width, u8 height);
void text_window_extent_set(void *unused, u8 *state, s16 base, s16 step, s16 end, s16 scale);
void fill_rect_88(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_55_copy(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_55(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_clear(u32 unused, u32 tiles, s16 x, s16 y, u8 cols, u8 rows);
void fill_rect_origin_pattern(u32 unused0, u32 tiles, u32 unused2, u32 unused3, u8 cols, u8 rows,
                              u32 pattern);
u32 load_u32(u32 *p);
u32 text_run_layout(struct TextHolder *holder, void *data, u32 mode);
u32 lang_table_pair(struct TextHolder *unused, u8 **table);
void bump_record(struct TextHolder *holder, u16 k);
void free_list_move(struct FreeListState *st, u32 blockStart);
u32 free_list_alloc(struct FreeListState *st, u32 wanted);
void free_text_pair(struct TextPair *pair, u32 flags);
struct FreeListState *build_record_chain(struct FreeListState *state, u32 start, u32 size, u32 count);
u16 angle_of_vector16(s32 x, s32 y);
void party_field_bit_set(s16 slot, s16 field, u16 bitIndex);
void party_field_bit_clear(s16 slot, s16 field, u16 bitIndex);
u32 decode_stream_run(struct ScriptThread *thread, u32 *out, struct GameVars *unused, u32 *vars,
                      u32 *localFlags, u32 *threadFlags);
u8 test_flag(u32 *localFlags, u32 *threadFlags, u16 flag);
void set_flag(u32 *localFlags, u32 *threadFlags, u16 flag, u8 value);
u16 read_var(u16 id);
void write_var(u16 id, u16 value);
void free_var_block(void);
void alloc_var_block(void);
u32 save_counter_countdown(u16 id);
u32 inc_counter(u16 id);
void set_word_slot(u32 *vars, u32 *threadVars, s16 index, u32 value);
u32 get_word_slot(u32 *vars, u32 *threadVars, s16 index);
void set_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id, u32 value);
u32 get_var(u32 *vars, u32 *threadVars, u32 *localFlags, u32 *threadFlags, s16 id);
void free_flag_block(void);
void alloc_flag_block(void);
u32 draw_text_item(void *ctx, struct TextHolder *obj, void *unused, s32 *args);
u32 apply_obj_mode(void *unused0, void *unused1, s32 *args);
u32 update_obj_counters(void *unused0, void *unused1, u32 *cmd);
u32 set_obj_flag(void *ctx, void *unused, u32 *args);
u32 cmd_update_and_store(void *ctx, struct ScriptThread *thread, s32 *cmd, u32 *vars);
u32 cmd_read_store(void *ctx, struct ScriptThread *thread, u32 *args, u32 *vars);
u32 counter_step_and_branch(void *ctx, struct ScriptThread *thread, struct CounterRec *rec);
void set_obj_params_a(void *ctx, struct ScriptThread *obj, u32 word8, u32 wordC, u16 halfA2, u8 byteA5);
void set_obj_params_b(void *ctx, struct ScriptThread *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4);
void clear_obj_fields(void *ctx, struct ScriptThread *obj, struct ScriptThread *linked);
void reset_obj_params_a(void *ctx, struct ScriptThread *obj, u32 first, u32 second, u16 halfA2Value,
                        u8 byteA5Value);
void reset_obj_params_b(void *ctx, struct ScriptThread *obj, u32 word0, u32 word4, u16 halfA0, u8 byteA4);
u8 flags_vars_set_obj_state(void *ctx, struct ScriptThread *obj, struct Sprite *sub, u8 wait, u8 flip);
u32 direction_octant(void *root, s32 from_x, s32 from_y, s32 to_x, s32 to_y);
void unpack_stream_values(void *ctx, u32 *args, u32 *outX, u32 *outY, u32 *outZ);
void tick_obj_timer(void *ctx, struct ScriptThread *thread);
u32 compare_op(void *ctx, u32 op, u32 a, u32 b);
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
u32 branch_if_list_entry(void *ctx, struct SlotTable *table, struct ScriptThread *thread, u32 *id);
u32 stub_return_1_b(void);
u32 clear_list_entry(void *ctx, struct SlotTable *table, void *unused, u32 *id);
u32 set_var_from_text_byte(void *ctx, struct ScriptThread *thread, s16 *varIndex, u32 *vars);
u32 store_if_text_byte(void *ctx, struct ScriptThread *thread, u32 *args);
u32 copy_if_slot_bit(void *ctx, struct TextHolder *text, struct ScriptThread *thread, u32 *args);
u32 set_ramp0_if_zero(void *ctx, void *unused, u32 *rec);
u32 slot_value_cmd(void *ctx, struct ScriptThread *thread, u32 *args);
u32 set_slot_param(void *ctx, void *unused, u32 *args);
u32 slot_target_cmd(void *ctx, struct ScriptThread *thread, u32 *args);
u32 set_text_window_32(void *ctx, void *unused, u32 *arg);
u32 bump_or_branch_record(void *unused, struct TextHolder *text, struct ScriptThread *thread, u32 *args);
u32 map_rects_cmd(void *ctx, struct TextHolder *text, void *unused, u32 *slotArg);
u32 branch_if_state_bit(void *ctx, struct TextHolder *text, struct ScriptThread *thread, u32 *args);
u32 draw_text_item_raw(void *ctx, struct TextHolder *text, void *unused, struct TextItemRec *rec);
u32 text_item_draw_stored_flags(void *ctx, struct TextHolder *text, void *unused, struct TextItemRec *rec);
u32 set_obj_word9c_flag(void *ctx, struct ScriptThread *thread, u32 *count);
u32 set_obj_word0_saved(void *ctx, struct ScriptThread *thread, u32 *record);
u32 restore_obj_word0(void *ctx, struct ScriptThread *thread);
/* Node command handlers run by run_node_command */
u32 reset_cursor(void *ctx, struct ScriptThread *thread);
void update_owner_objects(struct ScriptTask *owner);
void update_obj_sub_state(void *ctx, struct FieldObj *obj, struct ScriptThread *thread);
void set_obj_mode(struct ScriptTask *owner, struct FieldObj *obj, u8 mode, u32 pc);
u32 step_effect_slot(struct ScriptTask *owner, struct FieldObj *obj, struct ScriptThread *thread);
u32 obj_command_dispatch(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *thread,
                         u32 *args);
u32 effect_entry_step(struct ScriptTask *owner, struct FieldObj *ent, struct ScriptThread *rec, u32 *args,
                      u8 cur);

#endif /* GUARD_TEXT_TEXT_WINDOW_H */
