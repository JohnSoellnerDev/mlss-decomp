#ifndef GUARD_SCENE_SCENE_SETUP_H
#define GUARD_SCENE_SCENE_SETUP_H

#include "global.h"

struct GameState;
struct IrisObj;
struct Task;
struct TileRing;
struct TransObj;
struct TransSpawn;
#include "struct/vec2.h"

/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero and
 * dropping-object message handlers. */

void scene_setup(s32 scene);
void store_byte_base_53c(s32 index, u8 value);
u8 game_var_read(s32 index);
void game_var_write(s32 index, u8 value);
void obj_run_callbacks(void);
struct IrisObj *obj_init_table(struct IrisObj *iris);
void cam_update(struct IrisObj *iris, u32 mode);
void obj_place_on_screen(struct IrisObj *iris, struct Vec2 *hero);
void obj_build_iris_rows(struct IrisObj *iris, struct Vec2 *hero);
void obj_set_flag_08(struct IrisObj *iris, s32 on);
void obj_set_behavior_table(struct IrisObj *iris, s32 radius);
s32 obj_get_base(struct IrisObj *iris);
void obj_set_value_steps(struct IrisObj *iris, s32 value);
void call_zeroed_arg_block(struct IrisObj *iris);
void obj_clear_flag_01(struct IrisObj *iris);
void obj_set_flag_01(struct IrisObj *iris);
void obj_set_vy_if_free(struct IrisObj *iris, s32 vy);
u32 obj_point_in_iris(struct IrisObj *iris, struct Vec2 *point, struct Vec2 *hero);
void obj_set_iris(struct IrisObj *iris, struct Vec2 *centre, struct Vec2 *hero, s32 radius);
struct Vec2 *obj_ofs_addr(struct IrisObj *iris);
void obj_apply_flag_offsets(struct IrisObj *iris);
void obj_destroy_iris(struct IrisObj *iris, u32 freeFlags);
void sync_script_vars(void);
void hblank_iris_window(void);
u32 hitboxes_overlap(struct TransObj *a, struct TransObj *b);
void *scene_init_display(void *obj, u32 kind, const void *table);
void scene_teardown(struct GameState *state, u32 task);
void scene_build_state(struct GameState *scene);
void scene_release_objects(struct GameState *state);
s32 transition_scene_update(struct GameState *game);
void game_update_camera(struct GameState *game);
void game_clamp_camera(struct GameState *game);
struct TransObj *obj_create(void *unused, const struct TransSpawn *spawn);
void game_set_chars_active(struct GameState *game, u32 active);
void scene_update_screen(struct Task *task);
u32 obj_mode_switch(struct TransObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 obj_tick_state(struct TransObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
u32 obj_mode_step(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 obj_mode_step_alt(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                      u8 msg);

#endif /* GUARD_SCENE_SCENE_SETUP_H */
