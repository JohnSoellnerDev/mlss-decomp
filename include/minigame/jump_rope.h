#ifndef GUARD_MINIGAME_JUMP_ROPE_H
#define GUARD_MINIGAME_JUMP_ROPE_H

#include "global.h"
#include "struct/vec.h"
#include "struct/stack_arg.h"

struct DialogWindow;
struct BorderFlagpole;
struct MiniObj;
struct MiniObjList;
struct Chuckorok;
struct ChuckolaBro;
struct ChuckolaPair;
struct ChuckolaGame;
struct Rope;
struct BorderBro;
struct MiniDrawTask;
struct BorderJump;
struct ChuckolaRock;
struct TileCanvas;
struct TimeBar;
struct Vec3;

/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and brothers, shots and
 * orbiters, and the screen state machine. */

struct TileCanvas *tile_canvas_init(struct TileCanvas *obj, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 pool, ByteArg hasSpans);
struct DialogWindow *dialog_init(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                 u16 palette);
void dialog_build_frame_tiles(struct DialogWindow *win, u32 (*gfx)[8]);
void dialog_open_plain(struct DialogWindow *win, u8 *src, s32 x, s32 y);
void dialog_open(struct DialogWindow *win, u8 *src, s32 x, s32 y);
void dialog_say(struct DialogWindow *win, u8 *src, s32 x, s32 y, u32 flags);
u32 dialog_step(struct DialogWindow *win);
u8 dialog_slide_step(struct DialogWindow *win);
void dialog_slide_to(struct DialogWindow *win, s32 x, s32 y, s32 steps);
s32 dialog_update(struct DialogWindow *win);
void dialog_clear(struct DialogWindow *win);
void dialog_close(struct DialogWindow *win, u8 flush);
void dialog_upload_tiles(struct DialogWindow *win);
s32 dialog_text_height(u32 unused, u8 *p);
s32 dialog_text_width(u32 unused, u8 *state);
void dialog_destroy(struct DialogWindow *win, u32 flags);
void tile_canvas_fill_spans(struct TileCanvas *canvas, u32 color);
void tile_canvas_add_triangle(struct TileCanvas *canvas, u32 edges);
void tile_canvas_clear_spans(struct TileCanvas *canvas);
void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u32 red, u32 green, u32 blue);
void tile_canvas_ramp_palette(struct TileCanvas *canvas, u16 red, u16 green, u16 blue);
void tile_canvas_draw_line(struct TileCanvas *canvas, u32 line, u16 color);
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, u32 line, u16 color);
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_fill_rect(struct TileCanvas *canvas, u32 rect, u16 color);
void tile_canvas_clear(struct TileCanvas *canvas);
void tile_canvas_upload(struct TileCanvas *canvas);
void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY);
void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag);
void border_bro_draw(struct BorderBro *obj, s32 value);
void border_turner_draw(struct MiniObj *obj);
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *obj, struct MiniObjList *list);
struct BorderJump *border_jump_init(struct BorderJump *obj, u8 prio, const u8 *tag);
void border_jump_destroy(struct BorderJump *obj, u32 flags);
void border_jump_step(struct BorderJump *obj);
void border_jump_step_objs(struct BorderJump *obj);
void border_jump_menu(struct BorderJump *obj);
void border_jump_tutorial(struct BorderJump *obj);
void border_jump_play(struct BorderJump *obj);
void border_jump_draw_rope(struct BorderJump *obj);
void border_draw_task_step(struct MiniDrawTask *obj);
void border_jump_face(struct BorderJump *unused, struct MiniObj *obj, s32 x, s32 y);
void border_jump_move_rope(struct BorderJump *obj);
void border_jump_paused(struct BorderJump *obj);
void border_jump_start_turners(struct BorderJump *obj, const void *table_a, const void *table_b);
void border_jump_start_bros(struct BorderJump *obj, const void *mario_table, const void *luigi_table);
void border_flagpole_show_score(struct BorderFlagpole *sub, u32 score);
void border_flagpole_destroy(struct BorderFlagpole *obj, u32 free_flag);
void border_turner_destroy(struct MiniObj *obj, u32 flags);
struct MiniObj *border_turner_init(struct MiniObj *obj, const void *table, u32 x, u32 y);
void border_bro_reset(struct BorderBro *obj);
void border_bro_destroy(struct BorderBro *obj, u32 flags);
struct BorderBro *border_bro_init(struct BorderBro *obj, u32 a1, const void *a2, u32 a3);
void border_emote_step(struct MiniObj *obj, struct MiniObjList *list);
void border_emote_destroy(struct MiniObj *obj, u32 flags);
struct MiniObj *border_emote_init(struct MiniObj *obj, u32 anim, u32 x, u32 y, u32 z);
s32 rope_middle_x(struct Rope *rope);
s32 rope_middle_z(struct Rope *rope);
u32 rope_touches(struct Rope *obj, u32 x, u32 y, u32 z, u32 dist);
void rope_step(struct Rope *obj);
void rope_destroy(struct Rope *obj, u32 free_flag);
struct Rope *rope_init(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength);
void border_draw_task_destroy(struct MiniDrawTask *obj, u32 flags);
struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *obj, u8 kind, const u8 *tag);
void chuckola_bro_place(struct ChuckolaBro *obj, u32 mode, u32 angle, struct Vec3 *center, u32 anim);
struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *group, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z);
void chuckola_pair_place(struct ChuckolaPair *group, u32 mode);
void chuckola_pair_step(struct ChuckolaPair *obj, void *region, struct MiniObjList *list);
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *obj, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind);
void chuckola_rock_step(struct ChuckolaRock *shot, struct ChuckolaPair *pair, struct MiniObjList *objs);
u8 chuckola_rock_touches(struct ChuckolaRock *shot, struct ChuckolaBro *target);
struct Chuckorok *chuckorok_init(struct Chuckorok *obj, s32 centerX, s32 centerZ, s32 angle, u32 radiusX,
                                 u32 radiusZ, s32 moveTime);
u8 chuckorok_step(struct Chuckorok *obj, struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list);
struct TimeBar *time_bar_init(struct TimeBar *bar);
void time_bar_step(struct TimeBar *bar);
void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel);
struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *screen, u8 prio, const u8 *tag);
void chuckola_game_destroy(struct ChuckolaGame *screen, u32 freeMem);
void chuckola_game_step(struct ChuckolaGame *screen);
void chuckola_game_menu(struct ChuckolaGame *s);
void chuckola_game_tutorial(struct ChuckolaGame *s);
void chuckola_game_play(struct ChuckolaGame *obj);
void chuckola_game_draw(struct ChuckolaGame *obj);
void chuckola_draw_task_step(void);
void chuckola_game_hide_score(struct ChuckolaGame *obj);
void chuckola_game_show_score(struct ChuckolaGame *obj);
void chuckola_game_paused(struct ChuckolaGame *obj);
void chuckola_field_destroy(u8 *obj, u32 flags);
void chuckola_field_init(void);
void time_bar_boost(struct TimeBar *bar, s32 frames);
s32 time_bar_is_over(struct TimeBar *bar);
void time_bar_reset(struct TimeBar *bar);
void time_bar_destroy(struct TimeBar *bar, u32 freeObj);
void chuckola_trail_step(struct MiniObj *obj, struct MiniObjList *list);
void chuckola_trail_destroy(struct MiniObj *obj, u32 flags);
struct MiniObj *chuckola_trail_init(struct MiniObj *obj, struct Vec3 *pos, s32 offX, s32 offZ);
void chuckorok_start_throw(struct Chuckorok *obj, struct Vec3 *target, u16 shotKind);
void chuckorok_orbit(struct Chuckorok *obj);
void chuckorok_destroy(struct MiniObj *obj, u32 flags);
u8 chuckola_rock_try_catch(struct ChuckolaRock *shot, struct ChuckolaBro *part);
void chuckola_rock_fire(struct ChuckolaRock *shot, struct ChuckolaBro *part);
void chuckola_rock_destroy(struct MiniObj *obj, u32 flags);
void chuckola_pair_reset(struct ChuckolaPair *pair);
void chuckola_pair_destroy(u8 *obj, u32 flag);
void chuckola_bro_destroy(struct MiniObj *obj, u32 flags);
struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *obj, u32 kind, s32 distance, u32 index);
void start_hblank_scroll_dma(void);
void chuckola_draw_task_destroy(struct MiniDrawTask *task, u32 flags);
struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *obj, u8 kind, const u8 *tag);
u32 chuckorok_has_flag(struct Chuckorok *obj, u32 mask);
void chuckorok_clear_flag(struct Chuckorok *obj, u16 mask);
void chuckorok_set_flag(struct Chuckorok *obj, u16 mask);
u32 chuckola_bro_has_flag(struct ChuckolaBro *part, u32 mask);
void chuckola_bro_clear_flag(struct ChuckolaBro *part, u16 mask);
void chuckola_bro_set_flag(struct ChuckolaBro *part, u16 mask);

#endif /* GUARD_MINIGAME_JUMP_ROPE_H */
