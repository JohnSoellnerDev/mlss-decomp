#ifndef GUARD_TEXT_TEXT_WINDOW_H
#define GUARD_TEXT_TEXT_WINDOW_H

#include "global.h"
#include "struct/text_printer.h"

struct GameVars;
struct ScriptThread;
struct Emotes;
struct TextLayer;
struct TextBox;
struct TileHeap;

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

#endif /* GUARD_TEXT_TEXT_WINDOW_H */
