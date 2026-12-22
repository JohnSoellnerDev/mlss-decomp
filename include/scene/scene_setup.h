#ifndef GUARD_SCENE_SCENE_SETUP_H
#define GUARD_SCENE_SCENE_SETUP_H

#include "global.h"
#include "struct/obj_pos.h"

struct CamXY;
struct DropObj;
struct GameState;
struct HeroObj;
struct IrisObj;
struct PlacementRecord;
struct SceneState;

/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero and
 * dropping-object message handlers. */

void scene_setup(s32 scene);
void store_byte_base_53c(s32 index, u8 value);
u8 game_var_read(s32 index);
void game_var_write(s32 index, u8 value);
void obj_run_callbacks(void);
struct IrisObj *obj_init_table(struct IrisObj *obj);
void cam_update(struct IrisObj *cam, u32 mode);
void obj_place_on_screen(struct IrisObj *obj, struct CamXY *cam);
void obj_build_iris_rows(struct IrisObj *obj, s32 *offset);
void obj_set_flag_08(struct IrisObj *obj, s32 on);
void obj_set_behavior_table(struct IrisObj *obj, void *table);
s32 obj_get_base(struct IrisObj *obj);
void obj_set_value_steps(struct IrisObj *obj, s32 value);
void call_zeroed_arg_block(struct IrisObj *obj);
void obj_clear_flag_01(struct IrisObj *obj);
void obj_set_flag_01(struct IrisObj *obj);
void obj_set_vy_if_free(struct IrisObj *obj, s32 vy);
u32 obj_point_in_iris(struct IrisObj *obj, s32 *target, s32 *anchor);
void obj_set_iris(struct IrisObj *obj, s32 *target, s32 *anchor, s32 radius);
struct ObjPos *obj_ofs_addr(struct IrisObj *obj);
void obj_apply_flag_offsets(struct IrisObj *obj);
void obj_destroy_iris(struct IrisObj *obj, u32 freeFlags);
void sync_script_vars(void);
void hblank_iris_window(void);
u32 hitboxes_overlap(struct IrisObj *a, struct IrisObj *b);
void *scene_init_display(void *obj, u32 kind, const void *table);
void scene_teardown(struct SceneState *state, u32 task);
void scene_build_state(struct SceneState *scene);
void scene_release_objects(struct GameState *state);
s32 transition_scene_update(struct GameState *game);
void game_update_camera(struct GameState *game);
void game_clamp_camera(struct GameState *game);
void *obj_create(void *unused, struct PlacementRecord *record);
void game_set_chars_active(struct GameState *game, u32 active);
void scene_update_screen(void *node);
u32 obj_mode_switch(struct HeroObj *hero, void *ctx, u16 speed, u32 arg3, u8 msg);
u32 obj_tick_state(struct HeroObj *hero, void *view, s16 speed, u32 childArg);
u32 obj_mode_step(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode);
u32 obj_mode_step_alt(struct DropObj *obj, void *ctx, u16 gravity, u32 arg3, u8 mode);

#endif /* GUARD_SCENE_SCENE_SETUP_H */
