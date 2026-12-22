#ifndef GUARD_MINIGAME_JUMP_ROPE_H
#define GUARD_MINIGAME_JUMP_ROPE_H

#include "global.h"
#include "stack_arg.h"

struct ChildStatesObj;
struct DialogObj;
struct FourChildObj;
struct GridGroup;
struct GridLinesObj;
struct GridObj;
struct GridPart;
struct GroupObj;
struct ObjChildren;
struct ObjFlagPair;
struct ObjList;
struct ObjWithVt;
struct Orbiter;
struct OrbiterHub;
struct Phase4Obj;
struct Phase4Sub;
struct PhaseScreen;
struct PosXY;
struct ProjObj;
struct TilemapObj;
struct TimeBar;

/* Jump-rope minigame: its text windows and tiles, rope and grid lines, the turners and brothers, shots and
 * orbiters, and the screen state machine. */

struct TilemapObj *tilemap_obj_init(struct TilemapObj *obj, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 pool, ByteArg hasExtra);
s32 *window_obj_setup(s32 *win, u16 layer, u16 charBlock, u16 screenBlock, u16 palette);
void window_build_tiles(s32 *win, u32 (*gfx)[8]);
void window_layout_plain(s32 *win, u8 *src, s32 x, s32 y);
void win_set_layout(s32 *win, u8 *src, s32 x, s32 y);
void win_draw_text(s32 *win, u8 *src, s32 x, s32 y, u32 flags);
u32 obj_dialog_step(struct DialogObj *win);
u8 obj_slide_advance(u8 *obj);
void obj_slide_setup(u8 *obj, s32 x, s32 y, s32 steps);
s32 obj_flush_anim(u8 *obj);
void obj_release_tiles(u8 *win);
void obj_release_and_flush(u8 *win, u8 flush);
void obj_flush_tiles(u8 *obj);
s32 state_clamp_pair(u32 unused, u8 *p);
s32 state_byte_level(u32 unused, u8 *state);
void window_destroy(u8 *win, u32 flags);
void rom_offset_call_a(u8 *obj, u32 arg);
void rom_offset_call_b(u8 *obj, u32 base);
void rom_offset_call_c(u8 *obj);
void tilemap_write_entry(u8 *obj, u32 index, u32 tile, u32 pal, u32 extra);
void palette_fade16(u8 *obj, u32 red, u32 green, u32 blue);
void rom_offset_call_d(u8 *obj, u32 a, u16 b);
void obj_child_ram_call(u8 *grid, u32 args, u16 kind);
void rom_offset_call_e(u8 *obj, u32 a, u32 b, u16 c);
void rom_offset_call_f(u8 *obj, u32 a, u32 b, u16 c);
void rom_offset_call_g(u8 *obj, u32 a, u32 b, u16 c);
void rom_offset_call_h(u8 *obj, u32 a, u16 b);
void obj_clear_buffer(u8 *obj);
void obj_upload_tiles(u8 *obj);
void obj_set_offset(u8 *obj, s32 scrollX, s32 scrollY);
void obj_free_pair_bufs(u8 *obj, u32 flag);
void obj_refresh_flags(u8 *obj, s32 value);
void obj_update_anim_state(struct GridObj *obj);
u32 obj_create_four_children(struct FourChildObj *obj, u8 *list);
struct Phase4Obj *scene_init_kind2(struct Phase4Obj *obj, u8 prio, const void *tag);
void obj_end_sequence(struct Phase4Obj *obj, u32 flags);
void obj_state_machine(struct Phase4Obj *obj);
void obj_update_grid_children(struct Phase4Obj *obj);
void obj_panel_sequence(u8 *p);
void obj_key_state_update(struct Phase4Obj *obj);
void obj_phase4_step(struct Phase4Obj *obj);
void grid_lines_obj_draw_grid(void *obj);
void obj_frame_update(struct GridObj *obj);
void obj_set_dir_to_point(u32 unused0, struct GridObj *obj, s32 x, s32 y);
void obj_copy_end_points(struct GridObj *obj);
void obj_set_mode_if_flag8(struct GridObj *obj);
void obj_set_child_tables_28_2c(struct GridObj *obj, void *table_a, void *table_b);
void obj_set_child_tables(struct Phase4Obj *obj, void *mario_table, void *luigi_table);
void obj_phase4_child_setup(struct Phase4Sub *sub, u32 score);
void obj_class_eb28_free(struct GridObj *obj, u32 free_flag);
void obj_class_eb38_destroy(struct GridObj *obj, u32 flags);
struct GridObj *init_vt_08cdeb38(struct GridObj *obj, const void *table, u32 x, u32 y);
void obj_reset_flags(struct GridObj *obj);
void obj_class_eb48_destroy(struct GridObj *obj, u32 flags);
struct GridObj *init_vt_08cdeb48(struct GridObj *obj, u32 a1, const void *a2, u32 a3);
void obj_step_remove_when_done(struct GridObj *obj, struct ObjList *list);
void obj_class_eb58_destroy(struct GridObj *obj, u32 flags);
struct GridObj *init_vt_08cdeb58(struct GridObj *obj, u32 anim, u32 x, u32 y, u32 z);
s32 avg_fields_sdiv15_a(void *rope);
s32 avg_fields_sdiv15_b(void *rope);
u32 path_step_loop_call(struct GridObj *obj, u32 x, u32 y, u32 z, u32 dist);
void path_step_main_call(struct GridObj *obj);
void path_free(struct GridObj *obj, u32 free_flag);
struct GridObj *path_init(struct GridObj *obj, u32 a1, u32 a2, u32 a3);
void obj_remove_task_eb10(struct GridObj *obj, u32 flags);
struct GridObj *init_vt_08cdeb10(struct GridObj *obj, u8 kind, u8 *data);
void obj_place_child(struct GridObj *obj, u32 mode, u32 angle, s32 *center, u32 anim);
struct GridGroup *create_obj_group_main(struct GridGroup *group, void *objList, s32 x, s32 y, s32 z);
void obj_place_pair(struct GridGroup *group, u32 mode);
void grid_lines_obj_step_motion(struct GridLinesObj *obj, void *region, void *list);
struct ProjObj *obj_init_projectile(struct ProjObj *obj, struct PosXY *src, struct PosXY *dst,
                                    u32 fromPlayer);
void obj_line_bounce_step(struct ProjObj *shot, struct GridLinesObj *pair, void *orbiterList);
u8 obj_check_contact(struct ProjObj *shot, struct GridPart *target);
struct Orbiter *obj_init_bullet(struct Orbiter *obj, s32 centerX, s32 centerY, s32 angle, u32 radiusX,
                                u32 radiusY, s32 moveTime);
u8 obj_node_update(struct Orbiter *obj, struct OrbiterHub *hub, u32 turn, void *list);
struct TimeBar *obj_init_counter(struct TimeBar *bar);
void obj_counter_step(struct TimeBar *bar);
void obj_clamp_pos(void *region, struct PosXY *pos, struct PosXY *vel);
struct ChildStatesObj *obj_init_screen(struct ChildStatesObj *screen, u8 prio, const void *tag);
void obj_destroy_all(struct ChildStatesObj *screen, u32 freeMem);
void child_states_obj_run_state(struct ChildStatesObj *screen);
void child_states_obj_run_stage(struct PhaseScreen *s);
void obj_run_phases(struct PhaseScreen *s);
void obj_run_substates(u8 *obj);
void obj_update_children(u8 *obj);
void child_states_obj_list_pass_store(void);
void obj_clear_flag490_8(u8 *obj);
void obj_set_flag490_8(u8 *obj);
void child_states_obj_state4_if_flag8(u8 *obj);
void obj_helpers_c0f8(u8 *obj, u32 flags);
void obj_callback_noop(void);
void obj_counter_add(u8 *obj, s32 delta);
s32 obj_counter_reached(u8 *obj);
void obj_counter_reset(u8 *obj);
void obj_children_destroy(struct ObjChildren *obj, u32 freeObj);
void obj_remove_if_child_flagged(struct ObjWithVt *obj, struct ObjList *list);
void obj_destroy_eb98(struct GroupObj *obj, u32 flags);
struct GroupObj *obj_init_sprite_offset(struct GroupObj *obj, s32 *pos, s32 offX, s32 offZ);
void obj_init_fields_8c_load(u8 *obj, u32 a1, u16 a2);
void child_states_obj_orbit_step(struct GroupObj *obj);
void obj_destroy_eba8(struct GroupObj *obj, u32 flags);
u8 obj_near_mark(u8 *obj, u8 *other);
void obj_set_speed_from(u8 *proj, u8 *src);
void obj_destroy_ebb8(struct GroupObj *obj, u32 flags);
void obj_clear_flags_6c(struct ObjFlagPair *pair);
void obj_free_if_flag_bit0(u8 *obj, u32 flag);
void obj_destroy_ebc8(struct GroupObj *obj, u32 flags);
u8 *init_vt_08cdebc8(u8 *obj, u32 a, u32 b, u32 c);
void start_hblank_scroll_dma(void);
void obj_remove_eb80(u8 *task, u32 flags);
u8 *init_vt_08cdeb80(u8 *obj, u8 kind, u8 *data);
u32 obj_flag_helpers_90_6c(u8 *obj, u32 mask);
void obj_flags90_clear(u8 *obj, u16 mask);
void obj_flags90_set(u8 *obj, u16 mask);
u32 obj_flags6c_any_bit(u8 *obj, u32 mask);
void obj_flags6c_clear(u8 *obj, u16 mask);
void obj_flags6c_set(u8 *obj, u16 mask);

#endif /* GUARD_MINIGAME_JUMP_ROPE_H */
