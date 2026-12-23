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

/* The text window and the tile canvas of the minigames, "Border Jump" and "Chuckola Bounce" */

struct TileCanvas *tile_canvas_init(struct TileCanvas *canvas, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 heap, ByteArg hasSpans);
struct DialogWindow *dialog_init(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                 u16 palette);
void dialog_build_frame_tiles(struct DialogWindow *win, u32 (*gfx)[8]);
void dialog_open_plain(struct DialogWindow *win, u8 *text, s32 x, s32 y);
void dialog_open(struct DialogWindow *win, u8 *text, s32 x, s32 y);
void dialog_say(struct DialogWindow *win, u8 *text, s32 x, s32 y, u32 flags);
u32 dialog_step(struct DialogWindow *win);
u8 dialog_slide_step(struct DialogWindow *win);
void dialog_slide_to(struct DialogWindow *win, s32 x, s32 y, s32 frames);
s32 dialog_update(struct DialogWindow *win);
void dialog_clear(struct DialogWindow *win);
void dialog_close(struct DialogWindow *win, u8 flush);
void dialog_upload_tiles(struct DialogWindow *win);
s32 dialog_text_height(struct DialogWindow *win, u8 *text);
s32 dialog_text_width(struct DialogWindow *win, u8 *text);
void dialog_destroy(struct DialogWindow *win, u32 flags);
void tile_canvas_fill_spans(struct TileCanvas *canvas, u16 color);
void tile_canvas_add_triangle(struct TileCanvas *canvas, const struct Vec2 *corners);
void tile_canvas_clear_spans(struct TileCanvas *canvas);
void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u16 red, u16 green, u16 blue);
void tile_canvas_ramp_palette(struct TileCanvas *canvas, u16 red, u16 green, u16 blue);
void tile_canvas_draw_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color);
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color);
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_fill_rect(struct TileCanvas *canvas, const s32 *rect, u16 color);
void tile_canvas_clear(struct TileCanvas *canvas);
void tile_canvas_upload(struct TileCanvas *canvas);
void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY);
void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag);
void border_bro_draw(struct BorderBro *bro, s32 ropeY);
void border_turner_draw(struct MiniObj *turner);
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *flagpole, struct MiniObjList *list);
struct BorderJump *border_jump_init(struct BorderJump *game, u8 prio, const u8 *tag);
void border_jump_destroy(struct BorderJump *game, u32 flags);
void border_jump_step(struct BorderJump *game);
void border_jump_step_objs(struct BorderJump *game);
void border_jump_menu(struct BorderJump *game);
void border_jump_tutorial(struct BorderJump *game);
void border_jump_play(struct BorderJump *game);
void border_jump_draw_rope(struct BorderJump *game);
void border_draw_task_step(struct MiniDrawTask *drawTask);
void border_jump_face(struct BorderJump *game, struct MiniObj *obj, s32 x, s32 z);
void border_jump_move_rope(struct BorderJump *game);
void border_jump_paused(struct BorderJump *game);
void border_jump_start_turners(struct BorderJump *game, const void *script0, const void *script1);
void border_jump_start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript);
void border_flagpole_show_score(struct BorderFlagpole *flagpole, u32 score);
void border_flagpole_destroy(struct BorderFlagpole *flagpole, u32 flags);
void border_turner_destroy(struct MiniObj *turner, u32 flags);
struct MiniObj *border_turner_init(struct MiniObj *turner, const void *script);
void border_bro_reset(struct BorderBro *bro);
void border_bro_destroy(struct BorderBro *bro, u32 flags);
struct BorderBro *border_bro_init(struct BorderBro *bro, u32 sprite, const void *script);
void border_emote_step(struct MiniObj *emote, struct MiniObjList *list);
void border_emote_destroy(struct MiniObj *emote, u32 flags);
struct MiniObj *border_emote_init(struct MiniObj *emote, u32 anim, u32 x, u32 y, u32 z);
s32 rope_middle_z(struct Rope *rope);
s32 rope_middle_x(struct Rope *rope);
u32 rope_touches(struct Rope *rope, u32 x, u32 y, u32 z, u32 dist);
void rope_step(struct Rope *rope);
void rope_destroy(struct Rope *rope, u32 flags);
struct Rope *rope_init(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength);
void border_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);
void chuckola_bro_place(struct ChuckolaBro *bro, u32 mode, u32 angle, struct Vec3 *center, u32 anim);
struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *pair, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z);
void chuckola_pair_place(struct ChuckolaPair *pair, u32 mode);
void chuckola_pair_step(struct ChuckolaPair *pair, void *region, struct MiniObjList *list);
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *rock, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind);
void chuckola_rock_step(struct ChuckolaRock *rock, struct ChuckolaPair *pair, struct MiniObjList *objs);
u8 chuckola_rock_touches(struct ChuckolaRock *rock, struct ChuckolaBro *bro);
struct Chuckorok *chuckorok_init(struct Chuckorok *chuckorok, s32 centerX, s32 centerZ, s32 angle,
                                 u32 radiusX, u32 radiusZ, s32 moveTime);
u8 chuckorok_step(struct Chuckorok *chuckorok, struct ChuckolaPair *pair, u32 turn, struct MiniObjList *list);
struct TimeBar *time_bar_init(struct TimeBar *bar);
void time_bar_step(struct TimeBar *bar);
void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel);
struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *game, u8 prio, const u8 *tag);
void chuckola_game_destroy(struct ChuckolaGame *game, u32 flags);
void chuckola_game_step(struct ChuckolaGame *game);
void chuckola_game_menu(struct ChuckolaGame *game);
void chuckola_game_tutorial(struct ChuckolaGame *game);
void chuckola_game_play(struct ChuckolaGame *game);
void chuckola_game_draw(struct ChuckolaGame *game);
void chuckola_draw_task_step(void);
void chuckola_game_hide_score(struct ChuckolaGame *game);
void chuckola_game_show_score(struct ChuckolaGame *game);
void chuckola_game_paused(struct ChuckolaGame *game);
void chuckola_field_destroy(void *field, u32 flags);
void chuckola_field_init(void);
void time_bar_boost(struct TimeBar *bar, s32 frames);
s32 time_bar_is_over(struct TimeBar *bar);
void time_bar_reset(struct TimeBar *bar);
void time_bar_destroy(struct TimeBar *bar, u32 flags);
void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list);
void chuckola_trail_destroy(struct MiniObj *trail, u32 flags);
struct MiniObj *chuckola_trail_init(struct MiniObj *trail, struct Vec3 *pos, s32 offX, s32 offZ);
void chuckorok_start_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind);
void chuckorok_orbit(struct Chuckorok *chuckorok);
void chuckorok_destroy(struct MiniObj *chuckorok, u32 flags);
u8 chuckola_rock_try_catch(struct ChuckolaRock *rock, struct ChuckolaBro *bro);
void chuckola_rock_fire(struct ChuckolaRock *rock, struct ChuckolaBro *bro);
void chuckola_rock_destroy(struct MiniObj *rock, u32 flags);
void chuckola_pair_reset(struct ChuckolaPair *pair);
void chuckola_pair_destroy(struct ChuckolaPair *pair, u32 flags);
void chuckola_bro_destroy(struct MiniObj *bro, u32 flags);
struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index);
void start_hblank_scroll_dma(void);
void chuckola_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);
u32 chuckorok_has_flag(struct Chuckorok *chuckorok, u32 mask);
void chuckorok_clear_flag(struct Chuckorok *chuckorok, u16 mask);
void chuckorok_set_flag(struct Chuckorok *chuckorok, u16 mask);
u32 chuckola_bro_has_flag(struct ChuckolaBro *bro, u32 mask);
void chuckola_bro_clear_flag(struct ChuckolaBro *bro, u16 mask);
void chuckola_bro_set_flag(struct ChuckolaBro *bro, u16 mask);

#endif /* GUARD_MINIGAME_JUMP_ROPE_H */
