#ifndef GUARD_MINIGAME_JUMP_ROPE_H
#define GUARD_MINIGAME_JUMP_ROPE_H

#include "global.h"
#include "struct/triple.h"
#include "stack_arg.h"

struct DialogWindow;
struct FourChildObj;
struct MiniObj;
struct MiniObjList;
struct Orbiter;
struct PairPart;
struct PlayerPair;
struct RingGame;
struct Rope;
struct RopeBrother;
struct MiniDrawTask;
struct RopeJump;
struct Shot;
struct TileCanvas;
struct TimeBar;
struct Triple;

/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and brothers, shots and
 * orbiters, and the screen state machine. */

struct TileCanvas *tilemap_obj_init(struct TileCanvas *obj, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 pool, ByteArg hasSpans);
struct DialogWindow *window_obj_setup(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                      u16 palette);
void window_build_tiles(struct DialogWindow *win, u32 (*gfx)[8]);
void window_layout_plain(struct DialogWindow *win, u8 *src, s32 x, s32 y);
void win_set_layout(struct DialogWindow *win, u8 *src, s32 x, s32 y);
void win_draw_text(struct DialogWindow *win, u8 *src, s32 x, s32 y, u32 flags);
u32 obj_dialog_step(struct DialogWindow *win);
u8 obj_slide_advance(struct DialogWindow *win);
void obj_slide_setup(struct DialogWindow *win, s32 x, s32 y, s32 steps);
s32 obj_flush_anim(struct DialogWindow *win);
void obj_release_tiles(struct DialogWindow *win);
void obj_release_and_flush(struct DialogWindow *win, u8 flush);
void obj_flush_tiles(struct DialogWindow *win);
s32 state_clamp_pair(u32 unused, u8 *p);
s32 state_byte_level(u32 unused, u8 *state);
void window_destroy(struct DialogWindow *win, u32 flags);
void rom_offset_call_a(struct TileCanvas *canvas, u32 color);
void rom_offset_call_b(struct TileCanvas *canvas, u32 edges);
void rom_offset_call_c(struct TileCanvas *canvas);
void tilemap_write_entry(struct TileCanvas *canvas, u32 index, u32 red, u32 green, u32 blue);
void palette_fade16(struct TileCanvas *canvas, u32 red, u32 green, u32 blue);
void rom_offset_call_d(struct TileCanvas *canvas, u32 line, u16 color);
void obj_child_ram_call(struct TileCanvas *canvas, u32 line, u16 color);
void rom_offset_call_e(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void rom_offset_call_f(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void rom_offset_call_g(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void rom_offset_call_h(struct TileCanvas *canvas, u32 rect, u16 color);
void obj_clear_buffer(struct TileCanvas *canvas);
void obj_upload_tiles(struct TileCanvas *canvas);
void obj_set_offset(struct TileCanvas *canvas, s32 scrollX, s32 scrollY);
void obj_free_pair_bufs(struct TileCanvas *canvas, u32 flag);
void obj_refresh_flags(struct RopeBrother *obj, s32 value);
void obj_update_anim_state(struct MiniObj *obj);
struct FourChildObj *obj_create_four_children(struct FourChildObj *obj, struct MiniObjList *list);
struct RopeJump *scene_init_kind2(struct RopeJump *obj, u8 prio, const u8 *tag);
void obj_end_sequence(struct RopeJump *obj, u32 flags);
void obj_state_machine(struct RopeJump *obj);
void obj_update_grid_children(struct RopeJump *obj);
void obj_panel_sequence(struct RopeJump *obj);
void obj_key_state_update(struct RopeJump *obj);
void obj_phase4_step(struct RopeJump *obj);
void grid_lines_obj_draw_grid(struct RopeJump *obj);
void obj_frame_update(struct MiniDrawTask *obj);
void obj_set_dir_to_point(struct RopeJump *unused, struct MiniObj *obj, s32 x, s32 y);
void obj_copy_end_points(struct RopeJump *obj);
void obj_set_mode_if_flag8(struct RopeJump *obj);
void obj_set_child_tables_28_2c(struct RopeJump *obj, const void *table_a, const void *table_b);
void obj_set_child_tables(struct RopeJump *obj, const void *mario_table, const void *luigi_table);
void obj_phase4_child_setup(struct FourChildObj *sub, u32 score);
void obj_class_eb28_free(struct FourChildObj *obj, u32 free_flag);
void obj_class_eb38_destroy(struct MiniObj *obj, u32 flags);
struct MiniObj *init_vt_08cdeb38(struct MiniObj *obj, const void *table, u32 x, u32 y);
void obj_reset_flags(struct RopeBrother *obj);
void obj_class_eb48_destroy(struct RopeBrother *obj, u32 flags);
struct RopeBrother *init_vt_08cdeb48(struct RopeBrother *obj, u32 a1, const void *a2, u32 a3);
void obj_step_remove_when_done(struct MiniObj *obj, struct MiniObjList *list);
void obj_class_eb58_destroy(struct MiniObj *obj, u32 flags);
struct MiniObj *init_vt_08cdeb58(struct MiniObj *obj, u32 anim, u32 x, u32 y, u32 z);
s32 avg_fields_sdiv15_a(struct Rope *rope);
s32 avg_fields_sdiv15_b(struct Rope *rope);
u32 path_step_loop_call(struct Rope *obj, u32 x, u32 y, u32 z, u32 dist);
void path_step_main_call(struct Rope *obj);
void path_free(struct Rope *obj, u32 free_flag);
struct Rope *path_init(struct Rope *obj, u32 gravity, u32 damping, u32 segmentLength);
void obj_remove_task_eb10(struct MiniDrawTask *obj, u32 flags);
struct MiniDrawTask *init_vt_08cdeb10(struct MiniDrawTask *obj, u8 kind, const u8 *tag);
void obj_place_child(struct PairPart *obj, u32 mode, u32 angle, struct Triple *center, u32 anim);
struct PlayerPair *create_obj_group_main(struct PlayerPair *group, struct MiniObjList *objList, s32 x, s32 y,
                                         s32 z);
void obj_place_pair(struct PlayerPair *group, u32 mode);
void grid_lines_obj_step_motion(struct PlayerPair *obj, void *region, struct MiniObjList *list);
struct Shot *obj_init_projectile(struct Shot *obj, struct Triple *src, struct Triple *dst, u32 kind);
void obj_line_bounce_step(struct Shot *shot, struct PlayerPair *pair, struct MiniObjList *objs);
u8 obj_check_contact(struct Shot *shot, struct PairPart *target);
struct Orbiter *obj_init_bullet(struct Orbiter *obj, s32 centerX, s32 centerZ, s32 angle, u32 radiusX,
                                u32 radiusZ, s32 moveTime);
u8 obj_node_update(struct Orbiter *obj, struct PlayerPair *pair, u32 turn, struct MiniObjList *list);
struct TimeBar *obj_init_counter(struct TimeBar *bar);
void obj_counter_step(struct TimeBar *bar);
void obj_clamp_pos(void *unused, struct Triple *pos, struct Triple *vel);
struct RingGame *obj_init_screen(struct RingGame *screen, u8 prio, const u8 *tag);
void obj_destroy_all(struct RingGame *screen, u32 freeMem);
void child_states_obj_run_state(struct RingGame *screen);
void child_states_obj_run_stage(struct RingGame *s);
void obj_run_phases(struct RingGame *s);
void obj_run_substates(struct RingGame *obj);
void obj_update_children(struct RingGame *obj);
void child_states_obj_list_pass_store(void);
void obj_clear_flag490_8(struct RingGame *obj);
void obj_set_flag490_8(struct RingGame *obj);
void child_states_obj_state4_if_flag8(struct RingGame *obj);
void obj_helpers_c0f8(u8 *obj, u32 flags);
void obj_callback_noop(void);
void obj_counter_add(struct TimeBar *bar, s32 frames);
s32 obj_counter_reached(struct TimeBar *bar);
void obj_counter_reset(struct TimeBar *bar);
void obj_children_destroy(struct TimeBar *bar, u32 freeObj);
void obj_remove_if_child_flagged(struct MiniObj *obj, struct MiniObjList *list);
void obj_destroy_eb98(struct MiniObj *obj, u32 flags);
struct MiniObj *obj_init_sprite_offset(struct MiniObj *obj, struct Triple *pos, s32 offX, s32 offZ);
void obj_init_fields_8c_load(struct Orbiter *obj, struct Triple *target, u16 shotKind);
void child_states_obj_orbit_step(struct Orbiter *obj);
void obj_destroy_eba8(struct MiniObj *obj, u32 flags);
u8 obj_near_mark(struct Shot *shot, struct PairPart *part);
void obj_set_speed_from(struct Shot *shot, struct PairPart *part);
void obj_destroy_ebb8(struct MiniObj *obj, u32 flags);
void obj_clear_flags_6c(struct PlayerPair *pair);
void obj_free_if_flag_bit0(u8 *obj, u32 flag);
void obj_destroy_ebc8(struct MiniObj *obj, u32 flags);
struct PairPart *init_vt_08cdebc8(struct PairPart *obj, u32 kind, s32 distance, u32 index);
void start_hblank_scroll_dma(void);
void obj_remove_eb80(struct MiniDrawTask *task, u32 flags);
struct MiniDrawTask *init_vt_08cdeb80(struct MiniDrawTask *obj, u8 kind, const u8 *tag);
u32 obj_flag_helpers_90_6c(struct Orbiter *obj, u32 mask);
void obj_flags90_clear(struct Orbiter *obj, u16 mask);
void obj_flags90_set(struct Orbiter *obj, u16 mask);
u32 obj_flags6c_any_bit(struct PairPart *part, u32 mask);
void obj_flags6c_clear(struct PairPart *part, u16 mask);
void obj_flags6c_set(struct PairPart *part, u16 mask);

#endif /* GUARD_MINIGAME_JUMP_ROPE_H */
